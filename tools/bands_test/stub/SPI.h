#pragma once
#include "Arduino.h"
struct SPISettings { SPISettings(...) {} };
struct SPIClass { void begin(...) {} void end() {} void beginTransaction(SPISettings) {} void endTransaction() {} uint8_t transfer(int) { return 0; } uint16_t transfer16(int) { return 0; }
  void transfer(void*, size_t) {} void setBitOrder(int) {} void setDataMode(int) {} void setFrequency(int) {} };
inline SPIClass SPI;
