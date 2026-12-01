#include "cloud.h"

#include <WiFi.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <time.h>

#include "chatconfig.h"
#include "jsonbuffer.h"
#include "utf8.h"

namespace {
constexpr const char *ChatUrl = "https://open.bigmodel.cn/api/paas/v4/chat/completions";
constexpr const char *AsyncUrl = "https://open.bigmodel.cn/api/paas/v4/async/chat/completions";
constexpr const char *ResultUrl = "https://open.bigmodel.cn/api/paas/v4/async-result/";
constexpr const char *AsrUrl = "https://open.bigmodel.cn/api/paas/v4/audio/transcriptions";
constexpr unsigned RequestTimeoutMs = 120000;
constexpr unsigned IdleTimeoutMs = 45000;
constexpr size_t MaxJsonBytes = 49152;
constexpr size_t MaxEventBytes = 12288;

class CloudResponse {
 public:
  explicit CloudResponse(unsigned started) : started(started) {}
  ~CloudResponse() {
    if (client) esp_http_client_cleanup(client);
  }
  CloudResponse(const CloudResponse &) = delete;
  CloudResponse &operator=(const CloudResponse &) = delete;

  CloudResult open(const char *url, const uint8_t *body, size_t size, const char *contentType, bool streaming) {
    if (WiFi.status() != WL_CONNECTED) return {"Wi-Fi is disconnected."};
    if (time(nullptr) < Config::EarliestValidTime) return {"Waiting for network time to validate HTTPS certificates."};
    const unsigned timeout = remaining(IdleTimeoutMs);
    if (!timeout) return {"The cloud request timed out."};

    esp_http_client_config_t config = {};
    config.url = url;
    config.method = body ? HTTP_METHOD_POST : HTTP_METHOD_GET;
    config.crt_bundle_attach = esp_crt_bundle_attach;
    config.timeout_ms = timeout;
    config.disable_auto_redirect = true;
    client = esp_http_client_init(&config);
    if (!client) return {"Could not allocate an HTTPS connection."};

    if (esp_http_client_set_header(client, "Authorization", "Bearer " CHAT_BIGMODEL_API_KEY) != ESP_OK ||
        esp_http_client_set_header(client, "Accept", streaming ? "text/event-stream" : "application/json") != ESP_OK ||
        (body && esp_http_client_set_header(client, "Content-Type", contentType) != ESP_OK)) {
      return {"Could not prepare cloud request headers."};
    }
    if (esp_http_client_open(client, size) != ESP_OK) return {"HTTPS connection to BigModel failed."};
    for (size_t offset = 0; offset < size;) {
      if (!setTimeout(remaining(IdleTimeoutMs))) return {"The cloud upload timed out."};
      const int sent = esp_http_client_write(client, reinterpret_cast<const char *>(body + offset), size - offset);
      if (sent <= 0) return {"Cloud request upload failed."};
      offset += sent;
    }
    if (!setTimeout(remaining(IdleTimeoutMs)) || esp_http_client_fetch_headers(client) < 0) {
      return {"BigModel did not return valid HTTP headers in time."};
    }
    const int status = esp_http_client_get_status_code(client);
    if (status >= 200 && status < 300) {
      lastData = millis();
      readTimeout = streaming ? 250 : 1000;
      return {};
    }
    if (status == 401 || status == 403) return {"Check the BigModel API key and model access.", status};
    if (status == 429) return {"BigModel rate or quota limit reached.", status};
    if (status >= 500) return {"BigModel service error.", status};
    return {"BigModel rejected the request. Check the model and account configuration.", status};
  }

  int read(char *buffer, size_t size) {
    // ESP-IDF removes HTTP chunk framing before returning body bytes.
    while (millis() - lastData < IdleTimeoutMs && setTimeout(remaining(readTimeout))) {
      const int count = esp_http_client_read(client, buffer, size);
      if (count > 0) {
        lastData = millis();
        return count;
      }
      if (esp_http_client_is_complete_data_received(client)) return 0;
      if (count == -ESP_ERR_HTTP_EAGAIN) continue;
      error = "BigModel closed an incomplete response.";
      return -1;
    }
    error = "The cloud response timed out.";
    return -1;
  }

  const char *error = nullptr;

 private:
  unsigned remaining(unsigned cap) const {
    const unsigned elapsed = millis() - started;
    return elapsed < RequestTimeoutMs ? min(cap, RequestTimeoutMs - elapsed) : 0;
  }

  bool setTimeout(unsigned timeout) {
    return timeout && esp_http_client_set_timeout_ms(client, timeout) == ESP_OK;
  }

  esp_http_client_handle_t client = nullptr;
  const unsigned started;
  unsigned lastData = 0;
  unsigned readTimeout = 1000;
};

struct JsonBody {
  CloudResponse &response;
  unsigned char buffer[768];
  size_t used = 0;
  int next = 0;
  int end = 0;
  bool oversized = false;

  int read() {
    if (end < 0) return -1;
    if (next == end) {
      next = 0;
      end = response.read(reinterpret_cast<char *>(buffer), sizeof(buffer));
      if (end <= 0) {
        end = -1;
        return -1;
      }
      used += end;
      if (used > MaxJsonBytes) {
        oversized = true;
        end = -1;
        return -1;
      }
    }
    return buffer[next++];
  }
};

CloudResult readJson(const char *url, const uint8_t *body, size_t size, const char *type,
                     unsigned started, JsonDocument &document, const JsonDocument &filter) {
  CloudResponse response(started);
  CloudResult result = response.open(url, body, size, type, false);
  if (result.error) return result;
  JsonBody input{response};
  const auto parse = deserializeJson(document, input, DeserializationOption::Filter(filter));
  if (!parse && document.is<JsonObject>()) {
    for (int c = input.read(); c >= 0; c = input.read()) {
      if (c != ' ' && c != '\n' && c != '\r' && c != '\t') return {"BigModel returned unexpected data after its JSON response."};
    }
    if (!input.oversized && !response.error) {
      if (!document["error"].isNull()) return {"BigModel returned an API error. Check the account and model settings."};
      return {};
    }
  }
  if (input.oversized) return {"The cloud response exceeded the device limit."};
  return {response.error ? response.error : "BigModel returned invalid JSON."};
}

CloudResult finishResult(const char *reason, const String &reply) {
  if (strcmp(reason, "sensitive") == 0) return {"BigModel filtered the response."};
  if (strcmp(reason, "model_context_window_exceeded") == 0) return {"BigModel rejected the conversation context length."};
  const bool truncated = strcmp(reason, "length") == 0;
  if (*reason && strcmp(reason, "stop") != 0 && !truncated) return {"BigModel ended generation without a complete reply."};
  if (reply.isEmpty() && truncated) return {"BigModel reached the token limit before returning reply text."};
  if (reply.isEmpty()) return {"BigModel returned no reply text."};
  return {nullptr, 0, truncated};
}

CloudResult readCompletion(JsonVariantConst choice, String &reply) {
  const JsonString content = choice["message"]["content"].as<JsonString>();
  if (content.size() > Config::MaxReplyBytes) return {"The reply exceeded the device buffer."};
  if (!validUtf8(content.c_str(), content.size())) return {"BigModel returned invalid UTF-8 reply text."};
  if (content.size() && !reply.concat(content.c_str(), content.size())) return {"Could not allocate the reply buffer."};
  return finishResult(choice["finish_reason"] | "", reply);
}

CloudResult readStream(const SerializedJson &payload, String &reply, ReplyProgress progress, unsigned started) {
  String line;
  String data;
  String finishReason;
  const char *error = nullptr;
  bool done = false;
  unsigned lastUpdate = millis();
  JsonDocument filter;
  filter["choices"][0]["delta"]["content"] = true;
  filter["choices"][0]["finish_reason"] = true;
  filter["error"]["code"] = true;
  JsonDocument event;

  auto consumeLine = [&]() {
    if (line.startsWith("data:")) {
      const unsigned offset = line[5] == ' ' ? 6 : 5;
      if (data.length() + line.length() - offset + 1 > MaxEventBytes ||
          (!data.isEmpty() && !data.concat('\n')) || !data.concat(line.c_str() + offset, line.length() - offset)) {
        error = "A cloud stream event exceeded the device buffer.";
      }
    } else if (line.isEmpty() && !data.isEmpty()) {
      if (data == "[DONE]") {
        done = true;
      } else if (deserializeJson(event, data, DeserializationOption::Filter(filter)) || !event.is<JsonObject>()) {
        error = "BigModel returned an invalid stream event.";
      } else if (!event["error"].isNull()) {
        error = "BigModel reported an error while streaming.";
      } else {
        JsonVariantConst choice = event["choices"][0];
        const char *reason = choice["finish_reason"] | "";
        if (*reason) {
          finishReason.clear();
          if (!finishReason.concat(reason)) error = "Could not allocate the reply status.";
        }
        const JsonString text = choice["delta"]["content"].as<JsonString>();
        if (!validUtf8(text.c_str(), text.size())) {
          error = "BigModel returned invalid UTF-8 reply text.";
        } else if (reply.length() + text.size() > Config::MaxReplyBytes || (text.size() && !reply.concat(text.c_str(), text.size()))) {
          error = "The reply exceeded the device buffer.";
        }
        if (!error && text.size() && progress && millis() - lastUpdate >= 150) {
          progress(reply);
          lastUpdate = millis();
        }
      }
      data.remove(0);
    }
    line.remove(0);
  };

  CloudResponse response(started);
  CloudResult result = response.open(ChatUrl, reinterpret_cast<const uint8_t *>(payload.data.get()),
                                     payload.size, "application/json", true);
  if (result.error) return result;
  char chunk[768];
  bool afterCr = false;
  while (!done && !error) {
    const int count = response.read(chunk, sizeof(chunk));
    if (count <= 0) break;
    for (int i = 0; i < count && !done && !error; ++i) {
      const char byte = chunk[i];
      if (byte == '\r' || (byte == '\n' && !afterCr)) consumeLine();
      else if (byte == '\0') error = "BigModel returned an invalid stream event.";
      else if (byte != '\n' && (line.length() >= MaxEventBytes || !line.concat(byte))) {
        error = "A cloud stream line exceeded the device buffer.";
      }
      afterCr = byte == '\r';
    }
  }
  if (response.error) return {response.error};
  if (error) return {error};
  if (!done) return {"The BigModel stream ended before its completion marker."};
  return finishResult(finishReason.c_str(), reply);
}
}  // namespace

CloudResult requestChat(JsonDocument request, String &reply, ReplyProgress progress) {
  request["model"] = Config::Model;
  request["max_tokens"] = Config::MaxTokens;
  if (Config::Mode != ChatMode::Async) request["stream"] = Config::Mode == ChatMode::Streaming;
  if (strcmp(Config::Model, "glm-5.3") == 0) {
    request["thinking"]["type"] = "enabled";
    request["reasoning_effort"] = "low";
  }
  if (request.overflowed()) return {"Could not prepare the conversation request."};
  const SerializedJson payload(request);
  if (!payload.data) return {"Could not allocate the conversation request."};
  request.clear();
  const unsigned started = millis();
  if (Config::Mode == ChatMode::Streaming) return readStream(payload, reply, progress, started);

  JsonDocument filter;
  filter["id"] = true;
  filter["task_status"] = true;
  filter["choices"][0]["message"]["content"] = true;
  filter["choices"][0]["finish_reason"] = true;
  filter["error"]["code"] = true;
  JsonDocument doc;
  const bool async = Config::Mode == ChatMode::Async;
  CloudResult result = readJson(async ? AsyncUrl : ChatUrl, reinterpret_cast<const uint8_t *>(payload.data.get()),
                                payload.size, "application/json", started, doc, filter);
  if (result.error) return result;
  if (!async) return readCompletion(doc["choices"][0], reply);

  const auto id = doc["id"].as<JsonString>();
  if (strcmp(doc["task_status"] | "", "FAIL") == 0) return {"BigModel reported a failed asynchronous job."};
  if (!id.size() || id.size() > 128 || strspn(id.c_str(), "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz-_") != id.size()) {
    return {"BigModel did not return a valid asynchronous job ID."};
  }
  const String url = String(ResultUrl) + id.c_str();
  if (url.length() != strlen(ResultUrl) + id.size()) return {"Could not allocate the asynchronous result URL."};
  while (millis() - started < RequestTimeoutMs) {
    delay(1500);
    result = readJson(url.c_str(), nullptr, 0, nullptr, started, doc, filter);
    if (result.error) return result;
    const char *status = doc["task_status"] | "";
    if (strcmp(status, "PROCESSING") == 0) continue;
    if (strcmp(status, "FAIL") == 0) return {"BigModel reported a failed asynchronous job."};
    if (strcmp(status, "SUCCESS") == 0 || (!*status && doc["choices"].is<JsonArray>())) {
      return readCompletion(doc["choices"][0], reply);
    }
    return {"BigModel returned an unrecognized asynchronous job status."};
  }
  return {"The asynchronous BigModel job timed out."};
}

CloudResult requestTranscription(const uint8_t *body, size_t size, const char *contentType, String &text) {
  JsonDocument filter;
  filter["text"] = true;
  filter["error"]["code"] = true;
  JsonDocument doc;
  CloudResult result = readJson(AsrUrl, body, size, contentType, millis(), doc, filter);
  if (result.error) return result;
  const JsonString transcription = doc["text"].as<JsonString>();
  if (transcription.size() > Config::MaxPromptBytes) return {"The transcription exceeded the prompt limit."};
  if (!validUtf8(transcription.c_str(), transcription.size())) return {"BigModel returned invalid UTF-8 transcription text."};
  if (transcription.size() && !text.concat(transcription.c_str(), transcription.size())) return {"Could not allocate the transcription."};
  text.trim();
  if (text.isEmpty()) return {"No speech was transcribed."};
  return {};
}
