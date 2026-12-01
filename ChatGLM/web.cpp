#include "web.h"

#include <algorithm>
#include <esp_http_server.h>
#include <mbedtls/base64.h>

#include "app.h"
#include "chatconfig.h"
#include "index.h"
#include "jsonbuffer.h"
#include "utf8.h"

namespace {
constexpr char UserPrefix[] = "chat:";
constexpr size_t MaxPassword = 64;
constexpr unsigned BodyTimeoutMs = 3000;
unsigned char basicToken[1 + 4 * ((sizeof(UserPrefix) - 1 + MaxPassword + 2) / 3)];
size_t tokenLength = 0;

esp_err_t sendText(httpd_req_t *request, const char *status, const char *text = "") {
  httpd_resp_set_status(request, status);
  httpd_resp_set_type(request, "text/plain; charset=utf-8");
  return httpd_resp_sendstr(request, text);
}

bool authorize(httpd_req_t *request) {
  httpd_resp_set_hdr(request, "Cache-Control", "no-store");
  httpd_resp_set_hdr(request, "X-Content-Type-Options", "nosniff");
  httpd_resp_set_hdr(request, "X-Frame-Options", "DENY");
  char header[sizeof(basicToken) + 6];
  if (httpd_req_get_hdr_value_len(request, "Authorization") == 6 + tokenLength &&
      httpd_req_get_hdr_value_str(request, "Authorization", header, sizeof(header)) == ESP_OK &&
      strncasecmp(header, "Basic ", 6) == 0) {
    volatile unsigned char difference = 0;
    for (size_t i = 0; i < tokenLength; ++i) difference = difference | (header[6 + i] ^ basicToken[i]);
    if (difference == 0) return true;
  }
  httpd_resp_set_hdr(request, "WWW-Authenticate", "Basic realm=\"ESP32 ChatGLM\"");
  sendText(request, "401 Unauthorized", "Authentication required.");
  return false;
}

bool allowMutation(httpd_req_t *request) {
  if (!authorize(request)) return false;
  char header[2];
  if (httpd_req_get_hdr_value_str(request, "X-ESP32-Chat", header, sizeof(header)) == ESP_OK && strcmp(header, "1") == 0) return true;
  sendText(request, "403 Forbidden", "Required request header missing.");
  return false;
}

esp_err_t servePage(httpd_req_t *request) {
  if (!authorize(request)) return ESP_FAIL;
  httpd_resp_set_type(request, "text/html; charset=utf-8");
  httpd_resp_set_hdr(request, "Content-Security-Policy",
                     "default-src 'none'; script-src 'self'; style-src 'self'; connect-src 'self'; "
                     "frame-ancestors 'none'; base-uri 'none'; form-action 'none'");
  return httpd_resp_send(request, ChatPage, sizeof(ChatPage) - 1);
}

esp_err_t serveStyle(httpd_req_t *request) {
  if (!authorize(request)) return ESP_FAIL;
  httpd_resp_set_type(request, "text/css; charset=utf-8");
  return httpd_resp_send(request, ChatStyle, sizeof(ChatStyle) - 1);
}

esp_err_t serveScript(httpd_req_t *request) {
  if (!authorize(request)) return ESP_FAIL;
  httpd_resp_set_type(request, "text/javascript; charset=utf-8");
  return httpd_resp_send(request, ChatScript, sizeof(ChatScript) - 1);
}

esp_err_t serveStatus(httpd_req_t *request) {
  if (!authorize(request)) return ESP_FAIL;
  char query[17];  // "after=" and up to 10 decimal digits.
  char after[11];
  const bool hasRevision = httpd_req_get_url_query_str(request, query, sizeof(query)) == ESP_OK &&
                           httpd_query_key_value(query, "after", after, sizeof(after)) == ESP_OK &&
                           after[0] && strspn(after, "0123456789") == strlen(after);
  const uint64_t revision = hasRevision ? strtoull(after, nullptr, 10) : 0;
  JsonDocument document;
  if (!readStatus(document, hasRevision && revision <= UINT32_MAX, static_cast<uint32_t>(revision))) {
    return sendText(request, "500 Internal Server Error", "Could not allocate status response.");
  }
  if (document.isNull()) return sendText(request, "204 No Content");
  const SerializedJson json(document);
  if (!json.data) return sendText(request, "500 Internal Server Error", "Could not allocate status response.");
  document.clear();
  httpd_resp_set_type(request, "application/json; charset=utf-8");
  return httpd_resp_send(request, json.data.get(), json.size);
}

esp_err_t queueAction(httpd_req_t *request, Action action, String prompt = {}) {
  if (!startAction(action, std::move(prompt))) return sendText(request, "409 Conflict", "Another operation is already in progress.");
  return sendText(request, "202 Accepted");
}

esp_err_t startChat(httpd_req_t *request) {
  if (!allowMutation(request)) return ESP_FAIL;
  if (!request->content_len) return sendText(request, "400 Bad Request", "Enter a message first.");
  if (request->content_len > Config::MaxPromptBytes) {
    sendText(request, "413 Content Too Large", "The message exceeds the device's UTF-8 byte limit.");
    return ESP_FAIL;
  }
  char input[Config::MaxPromptBytes];
  size_t received = 0;
  const unsigned started = millis();
  while (received < request->content_len) {
    const int count = httpd_req_recv(request, input + received, request->content_len - received);
    if (count == HTTPD_SOCK_ERR_TIMEOUT || millis() - started >= BodyTimeoutMs) {
      sendText(request, "408 Request Timeout", "The message upload timed out.");
      return ESP_FAIL;
    }
    if (count <= 0) return ESP_FAIL;
    received += count;
  }
  if (!validUtf8(input, received)) return sendText(request, "400 Bad Request", "The message must be valid UTF-8 text.");

  String prompt(input, received);
  if (prompt.length() != received) return sendText(request, "500 Internal Server Error", "Could not allocate the message.");
  prompt.trim();
  if (prompt.isEmpty()) return sendText(request, "400 Bad Request", "Enter a message first.");
  return queueAction(request, Action::Chat, std::move(prompt));
}

esp_err_t clearChat(httpd_req_t *request) {
  if (!allowMutation(request)) return ESP_FAIL;
  if (request->content_len) {
    sendText(request, "400 Bad Request", "This endpoint takes no body.");
    return ESP_FAIL;
  }
  return queueAction(request, Action::Clear);
}
}  // namespace

bool beginWeb() {
  const size_t passwordLength = strlen(CHAT_WEB_PASSWORD);
  const char *password = CHAT_WEB_PASSWORD;
  if (passwordLength < 12 || passwordLength > MaxPassword ||
      std::any_of(password, password + passwordLength, [](unsigned char c) { return c < 0x21 || c > 0x7e; })) {
    Serial.println("Set CHAT_WEB_PASSWORD to 12–64 visible ASCII characters in secrets.h.");
    return false;
  }
  char credentials[sizeof(UserPrefix) + MaxPassword];
  snprintf(credentials, sizeof(credentials), "%s%s", UserPrefix, password);
  if (mbedtls_base64_encode(basicToken, sizeof(basicToken), &tokenLength,
                           reinterpret_cast<const unsigned char *>(credentials), strlen(credentials)) != 0) return false;

  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.server_port = Config::WebPort;
  config.stack_size = 8192;
  config.lru_purge_enable = true;
  config.recv_wait_timeout = 1;
  config.send_wait_timeout = 3;
  httpd_handle_t server;
  if (httpd_start(&server, &config) != ESP_OK) {
    Serial.println("Could not start the local HTTP server.");
    return false;
  }
  const httpd_uri_t routes[] = {
      {.uri = "/", .method = HTTP_GET, .handler = servePage, .user_ctx = nullptr},
      {.uri = "/chat.css", .method = HTTP_GET, .handler = serveStyle, .user_ctx = nullptr},
      {.uri = "/chat.js", .method = HTTP_GET, .handler = serveScript, .user_ctx = nullptr},
      {.uri = "/api/status", .method = HTTP_GET, .handler = serveStatus, .user_ctx = nullptr},
      {.uri = "/api/chat", .method = HTTP_POST, .handler = startChat, .user_ctx = nullptr},
      {.uri = "/api/history", .method = HTTP_DELETE, .handler = clearChat, .user_ctx = nullptr},
  };
  for (const auto &route : routes) {
    if (httpd_register_uri_handler(server, &route) != ESP_OK) {
      httpd_stop(server);
      Serial.println("Could not register local HTTP routes.");
      return false;
    }
  }
  return true;
}
