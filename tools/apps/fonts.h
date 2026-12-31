#pragma once
// The device's own letters, from TFT_eSPI, for the programs in this folder.
#include <stdint.h>
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t*)(p))
#include "Fonts/glcdfont.c"
#include "Fonts/Font16.c"
