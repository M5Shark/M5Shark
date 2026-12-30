// Just enough Arduino for the real TFT_eSPI library to run on a computer.
#pragma once
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <cmath>
#include <string>
#include <algorithm>
using std::min; using std::max;
#define PROGMEM
#define F(x) x
#define PSTR(x) x
#define pgm_read_byte(p) (*(const uint8_t*)(p))
#define pgm_read_word(p) (*(const uint16_t*)(p))
#define pgm_read_dword(p) (*(const uintptr_t*)(p))   // the library only reads pointers with this
#define HIGH 1
#define LOW 0
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define MSBFIRST 1
#define SPI_MODE0 0
#define SPI_MODE1 1
#define SPI_MODE2 2
#define SPI_MODE3 3
#define PI 3.14159265358979
#define radians(d) ((d) * PI / 180)
#define constrain(v, a, b) ((v) < (a) ? (a) : (v) > (b) ? (b) : (v))
#define bitRead(v, b) (((v) >> (b)) & 1)
typedef bool boolean; typedef uint8_t byte;
inline void pinMode(int, int) {} inline void digitalWrite(int, int) {} inline int digitalRead(int) { return 0; }
inline void delay(int) {} inline void delayMicroseconds(int) {} inline void yield() {}
inline uint32_t millis() { return 0; } inline uint32_t micros() { return 0; }
inline char* ltoa(long v, char* b, int r) { snprintf(b, 34, r == 16 ? "%lx" : "%ld", v); return b; }
struct String : std::string {
  using std::string::string; String() {} String(const std::string& s) : std::string(s) {}
  void toCharArray(char* b, unsigned n) const { snprintf(b, n, "%s", c_str()); }
};
struct Out { template <class... A> void print(A...) {} template <class... A> void println(A...) {} template <class... A> void printf(A...) {} };
inline Out Serial;
inline bool psramFound() { return false; }
inline uint32_t digitalPinToBitMask(int) { return 0; }
inline long random(long a, long b) { return b > a ? a + rand() % (b - a) : a; }
inline long random(long b) { return b > 0 ? rand() % b : 0; }
