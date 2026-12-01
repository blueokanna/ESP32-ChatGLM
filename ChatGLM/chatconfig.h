#pragma once

#include <Arduino.h>
#include <string.h>
#include <time.h>

#if __has_include("secrets.h")
#include "secrets.h"
#else
#include "secrets.example.h"
#endif

#ifndef CHAT_ENABLE_MIC
#define CHAT_ENABLE_MIC 0
#endif
#ifndef CHAT_ENABLE_UART_TTS
#define CHAT_ENABLE_UART_TTS 0
#endif
#ifndef CHAT_PERSIST_HISTORY
#define CHAT_PERSIST_HISTORY 0
#endif
#ifndef CHAT_MODE
#define CHAT_MODE Streaming
#endif
#ifndef CHAT_WIFI_PEAP_DOMAIN
#define CHAT_WIFI_PEAP_DOMAIN ""
#endif
#ifndef CHAT_WIFI_FALLBACK_1_PEAP_DOMAIN
#define CHAT_WIFI_FALLBACK_1_PEAP_DOMAIN ""
#endif
#ifndef CHAT_WIFI_FALLBACK_2_PEAP_DOMAIN
#define CHAT_WIFI_FALLBACK_2_PEAP_DOMAIN ""
#endif

enum class ChatMode { Sync, Async, Streaming };

namespace Config {
inline bool validBearerToken(const char *token, size_t length) {
  const size_t valueLength = strspn(token, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-._~+/");
  return valueLength && valueLength + strspn(token + valueLength, "=") == length;
}

constexpr const char *Model = "glm-5.3";
constexpr ChatMode Mode = ChatMode::CHAT_MODE;
constexpr const char *SystemPrompt = "Reply in the user's language. Be concise and state uncertainty when appropriate.";
constexpr unsigned MaxTokens = 2048;
constexpr size_t MaxPromptBytes = 2048;
constexpr size_t MaxReplyBytes = 8192;
constexpr uint16_t WebPort = 9898;
constexpr const char *TimeServer = "ntp.aliyun.com";
constexpr time_t EarliestValidTime = 1767225600;

constexpr int MicPin = 4;
constexpr int RecordPin = 6;
constexpr int ClearPin = 7;
constexpr int SpeechTx = 17;
constexpr int SpeechRx = 18;
}  // namespace Config
