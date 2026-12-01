#pragma once

#include <ArduinoJson.h>

enum class Action { Chat, Record, Clear };

bool beginApp();
bool startAction(Action action, String prompt = String());
bool readStatus(JsonDocument &document, bool hasRevision, uint32_t revision);
void handleButtons();
