#pragma once
// Big tables that no interrupt touches go to the extra memory (8 MB, mostly
// free). The chip's fast memory is what WiFi and Bluetooth need: with these
// tables in it, Bluetooth had no room to start.
#include <esp_heap_caps.h>
#include <stdlib.h>

inline void* sharkBig(size_t bytes) {
  void* p = heap_caps_calloc(1, bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  return p ? p : calloc(1, bytes);
}
