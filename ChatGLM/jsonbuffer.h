#pragma once

#include <ArduinoJson.h>
#include <memory>
#include <new>

struct SerializedJson {
  explicit SerializedJson(const JsonDocument &document)
      : size(measureJson(document)), data(new (std::nothrow) char[size + 1]) {
    if (data && serializeJson(document, data.get(), size + 1) != size) data.reset();
  }

  const size_t size;
  std::unique_ptr<char[]> data;
};
