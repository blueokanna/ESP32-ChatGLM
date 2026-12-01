#include "app.h"

#include <WiFi.h>
#include <esp_random.h>

#include "chatconfig.h"
#include "cloud.h"
#include "history.h"
#include "voice.h"

namespace {
enum class Phase { Idle, Recording, Chatting, Clearing, Ready, Error };

struct ConversationStatus {
  uint32_t id = 0;
  uint32_t revision = 0;
  uint32_t conversation = 0;
  Action action = Action::Chat;
  Phase phase = Phase::Idle;
  String prompt;
  String reply;
  CloudResult result;
  const char *warning = nullptr;
  bool retained = false;
};

History history;
ConversationStatus status;
SemaphoreHandle_t statusMutex = nullptr;
TaskHandle_t worker = nullptr;

struct StatusLock {
  StatusLock() { xSemaphoreTake(statusMutex, portMAX_DELAY); }
  ~StatusLock() { xSemaphoreGive(statusMutex); }
  StatusLock(const StatusLock &) = delete;
  StatusLock &operator=(const StatusLock &) = delete;
};

bool isWorking() {
  return status.phase == Phase::Recording || status.phase == Phase::Chatting || status.phase == Phase::Clearing;
}

const char *phaseName(Phase phase) {
  switch (phase) {
    case Phase::Idle: return "idle";
    case Phase::Recording: return "recording";
    case Phase::Chatting: return "chatting";
    case Phase::Clearing: return "clearing";
    case Phase::Ready: return "ready";
    case Phase::Error: return "error";
  }
  return "error";
}

template <typename Text>
void addMessage(JsonArray messages, const char *role, const Text &content) {
  JsonObject message = messages.add<JsonObject>();
  message["role"] = role;
  message["content"] = content;
}

CloudResult generateReply(const String &prompt, String &reply, ReplyProgress progress) {
  if (prompt.isEmpty()) return {"Could not prepare the conversation request."};
  JsonDocument request;
  JsonArray messages = request["messages"].to<JsonArray>();
  if (*Config::SystemPrompt) addMessage(messages, "system", Config::SystemPrompt);
  for (JsonObjectConst turn : history.turns()) {
    addMessage(messages, "user", turn["user"]);
    addMessage(messages, "assistant", turn["assistant"]);
  }
  addMessage(messages, "user", prompt);
  return requestChat(std::move(request), reply, progress);
}

void publishProgress(const String &reply) {
  StatusLock lock;
  if (!status.reply.reserve(reply.length())) return;
  status.reply = reply;
  ++status.revision;
}

void completeAction(Action action, const String &prompt, String reply, CloudResult result) {
  {
    StatusLock lock;
    if (action == Action::Clear) {
      if (!history.clear()) result.error = "Could not clear saved conversation history.";
      else ++status.conversation;
    } else if (!result.error) {
      const auto saved = history.add(prompt, reply);
      status.retained = saved == History::AddResult::Saved || saved == History::AddResult::StorageError;
      switch (saved) {
        case History::AddResult::Saved: break;
        case History::AddResult::TooLarge: status.warning = "This turn exceeds the conversation history limit."; break;
        case History::AddResult::StorageError: status.warning = "This turn is available in memory. Saving to flash failed."; break;
        case History::AddResult::MemoryError: status.warning = "Could not allocate space for this turn in history."; break;
      }
    }
    if (result.error) reply.clear();
    status.reply = std::move(reply);
    status.result = result;
    status.phase = result.error ? Phase::Error : Phase::Ready;
    ++status.revision;
  }
  if (result.error) Serial.printf("Chat job failed: %s (HTTP %d)\n", result.error, result.httpStatus);
}

void processActions(void *) {
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    Action action;
    String prompt;
    {
      StatusLock lock;
      action = status.action;
      prompt = status.prompt;
    }

    CloudResult result;
    String reply;
    if (action != Action::Clear) {
      if (action == Action::Record) {
        if (WiFi.status() != WL_CONNECTED) result.error = "Wi-Fi is disconnected.";
        else result = recordAndTranscribe(prompt);
        if (!result.error) {
          StatusLock lock;
          status.prompt = prompt;
          if (status.prompt.length() != prompt.length()) {
            result.error = "Could not allocate the transcribed message.";
          } else {
            status.phase = Phase::Chatting;
            ++status.revision;
          }
        }
      }
      if (!result.error) result = generateReply(prompt, reply, publishProgress);
      if (!result.error && action == Action::Record) speakReply(reply);
    }
    completeAction(action, prompt, std::move(reply), result);
  }
}

struct Button {
  void poll(int pin, Action action) {
    const bool pressed = digitalRead(pin) == LOW;
    const unsigned now = millis();
    if (pressed != last) {
      last = pressed;
      changed = now;
    }
    if (pressed == stable || now - changed < 40) return;
    stable = pressed;
    if (stable) startAction(action);
  }

  bool last = false;
  bool stable = false;
  unsigned changed = 0;
};
}  // namespace

bool beginApp() {
  history.begin();
  pinMode(Config::ClearPin, INPUT_PULLUP);
  if (CHAT_ENABLE_MIC) pinMode(Config::RecordPin, INPUT_PULLUP);
  beginSpeech();
  status.id = esp_random();
  status.revision = status.id;
  status.conversation = status.id;
  statusMutex = xSemaphoreCreateMutex();
  if (statusMutex && xTaskCreate(processActions, "chat-worker", 12288, nullptr, 1, &worker) == pdPASS) return true;
  if (statusMutex) vSemaphoreDelete(statusMutex);
  Serial.println("Could not start the chat worker.");
  return false;
}

bool startAction(Action action, String prompt) {
  if (!worker) return false;
  {
    StatusLock lock;
    if (isWorking()) return false;
    ++status.id;
    ++status.revision;
    status.action = action;
    status.prompt = std::move(prompt);
    status.reply.clear();
    status.result = {};
    status.warning = nullptr;
    status.retained = false;
    status.phase = action == Action::Clear ? Phase::Clearing : action == Action::Record ? Phase::Recording : Phase::Chatting;
  }
  xTaskNotifyGive(worker);
  return true;
}

bool readStatus(JsonDocument &document, bool hasRevision, uint32_t revision) {
  StatusLock lock;
  if (hasRevision && revision == status.revision) return true;
  document["id"] = status.id;
  document["revision"] = status.revision;
  document["conversation"] = status.conversation;
  document["phase"] = phaseName(status.phase);
  document["model"] = Config::Model;
  document["mode"] = Config::Mode == ChatMode::Streaming ? "streaming" : Config::Mode == ChatMode::Async ? "async" : "sync";
  document["action"] = status.action == Action::Clear ? "clear" : status.action == Action::Record ? "record" : "chat";
  document["prompt"] = status.prompt;
  document["reply"] = status.reply;
  document["promptLimit"] = Config::MaxPromptBytes;
  if (status.retained) document["retained"] = true;
  if (!hasRevision) document["turns"] = history.turns();
  if (status.result.error) document["error"] = status.result.error;
  if (status.result.httpStatus) document["httpStatus"] = status.result.httpStatus;
  if (status.result.truncated) document["truncated"] = true;
  if (status.warning) document["warning"] = status.warning;
  return !document.overflowed();
}

void handleButtons() {
  if (!worker) return;
  static Button clear;
  static Button record;
  clear.poll(Config::ClearPin, Action::Clear);
  if (CHAT_ENABLE_MIC) record.poll(Config::RecordPin, Action::Record);
}
