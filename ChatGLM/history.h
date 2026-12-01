#pragma once

#include <ArduinoJson.h>
#include <Preferences.h>

class History {
 public:
  enum class AddResult { Saved, TooLarge, StorageError, MemoryError };

  void begin();
  AddResult add(const String &prompt, const String &reply);
  bool clear();
  JsonArrayConst turns() const { return data.as<JsonArrayConst>(); }

 private:
  static constexpr size_t MaxStoredBytes = 8192;
  static constexpr size_t MaxTurns = 4;
  JsonDocument data;
  Preferences settings;
  bool writable = false;

  AddResult append(JsonString prompt, JsonString reply);
  bool save(const JsonDocument &document);
};
