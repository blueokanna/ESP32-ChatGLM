#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

struct CloudResult {
  const char *error = nullptr;
  int httpStatus = 0;
  bool truncated = false;
};

using ReplyProgress = void (*)(const String &reply);

CloudResult requestChat(JsonDocument request, String &reply, ReplyProgress progress);
CloudResult requestTranscription(const uint8_t *body, size_t size, const char *contentType, String &text);
