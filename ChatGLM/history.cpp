#include "history.h"

#include <SPIFFS.h>
#include <memory>

#include "chatconfig.h"
#include "jsonbuffer.h"
#include "utf8.h"

namespace {
constexpr const char *StorageKey = "turns";
constexpr const char *LegacyPath = "/chat_history.json";

bool validText(JsonString text, size_t limit) {
  return text.size() && text.size() <= limit && validUtf8(text.c_str(), text.size());
}
}  // namespace

void History::begin() {
  data.to<JsonArray>();
  if (!CHAT_PERSIST_HISTORY) return;
  writable = settings.begin("glm-chat", false);
  if (!writable) {
    Serial.println("Could not open history storage. Conversation is available in memory.");
    return;
  }
  if (settings.isKey(StorageKey)) {
    const size_t size = settings.getBytesLength(StorageKey);
    if (size && size <= MaxStoredBytes) {
      auto snapshot = std::unique_ptr<char[]>(new (std::nothrow) char[size]);
      JsonDocument stored;
      if (snapshot && settings.getBytes(StorageKey, snapshot.get(), size) == size &&
          !deserializeJson(stored, snapshot.get(), size) && stored.is<JsonArray>()) {
        for (JsonObjectConst turn : stored.as<JsonArrayConst>()) {
          const auto prompt = turn["user"].as<JsonString>();
          const auto reply = turn["assistant"].as<JsonString>();
          if (validText(prompt, Config::MaxPromptBytes) && validText(reply, Config::MaxReplyBytes)) append(prompt, reply);
        }
        return;
      }
    }
    Serial.println("Could not load the saved conversation history.");
    return;
  }

  // The previous sketch wrote one JSON object per line, often with assistant text only.
  // Import complete adjacent pairs. The original SPIFFS file is retained.
  if (SPIFFS.begin(false)) {
    File file = SPIFFS.open(LegacyPath, "r");
    if (file && file.size() <= 16384) {
      String pending;
      while (file.available()) {
        const String line = file.readStringUntil('\n');
        JsonDocument message;
        if (deserializeJson(message, line)) {
          pending.clear();
          continue;
        }
        const char *role = message["role"] | "";
        const auto content = message["content"].as<JsonString>();
        if (strcmp(role, "user") == 0 && validText(content, Config::MaxPromptBytes)) {
          pending = content.c_str();
          continue;
        }
        if (strcmp(role, "assistant") == 0 && !pending.isEmpty() && validText(content, Config::MaxReplyBytes)) {
          append(JsonString(pending.c_str(), pending.length()), content);
        }
        pending.clear();
      }
    }
    file.close();
    SPIFFS.end();
  }
  if (data.as<JsonArrayConst>().size() && !save(data)) {
    Serial.println("Could not save imported conversation history.");
  }
}

History::AddResult History::append(JsonString prompt, JsonString reply) {
  JsonArray turns = data.as<JsonArray>();
  const size_t index = turns.size();
  JsonObject turn = turns.add<JsonObject>();
  if (!turn["user"].set(prompt) || !turn["assistant"].set(reply)) {
    turns.remove(index);
    return AddResult::MemoryError;
  }
  if (measureJson(turn) + 2 > MaxStoredBytes) {
    turns.remove(index);
    return AddResult::TooLarge;
  }
  while (turns.size() > MaxTurns || measureJson(data) > MaxStoredBytes) turns.remove(0);
  return AddResult::Saved;
}

bool History::save(const JsonDocument &document) {
  if (!CHAT_PERSIST_HISTORY) return true;
  if (!writable) return false;
  const SerializedJson snapshot(document);
  return snapshot.data && settings.putBytes(StorageKey, snapshot.data.get(), snapshot.size) == snapshot.size;
}

History::AddResult History::add(const String &prompt, const String &reply) {
  const auto result = append(JsonString(prompt.c_str(), prompt.length()), JsonString(reply.c_str(), reply.length()));
  return result == AddResult::Saved && !save(data) ? AddResult::StorageError : result;
}

bool History::clear() {
  JsonDocument empty;
  if (empty.to<JsonArray>().isNull() || !save(empty)) return false;
  data = std::move(empty);
  return true;
}
