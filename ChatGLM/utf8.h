#pragma once

#include <stddef.h>
#include <stdint.h>

inline bool validUtf8(const char *text, size_t size) {
  for (size_t i = 0; i < size;) {
    const uint8_t first = text[i++];
    if (first == 0) return false;
    if (first < 0x80) continue;
    if (first < 0xc2 || first > 0xf4) return false;

    const size_t tail = first < 0xe0 ? 1 : first < 0xf0 ? 2 : 3;
    if (tail > size - i) return false;
    const uint8_t second = text[i];
    if ((first == 0xe0 && second < 0xa0) || (first == 0xed && second > 0x9f) ||
        (first == 0xf0 && second < 0x90) || (first == 0xf4 && second > 0x8f)) return false;
    for (size_t end = i + tail; i < end; ++i) {
      if ((static_cast<uint8_t>(text[i]) & 0xc0) != 0x80) return false;
    }
  }
  return true;
}
