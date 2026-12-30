#pragma once
#include "Arduino.h"
struct Print { virtual size_t write(uint8_t) = 0; virtual ~Print() {}
  template <class... A> size_t print(A...) { return 0; } template <class... A> size_t println(A...) { return 0; } };
