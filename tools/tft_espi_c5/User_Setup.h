// M5SHARK v8 display setup — pin map validated by build-shark-v8.ps1.
// ILI9341 over SPI with XPT2046-shareable CS wiring and PWM backlight.
#define ILI9341_DRIVER

#define TFT_MISO 2
#define TFT_MOSI 7
#define TFT_SCLK 6
#define TFT_CS   23
#define TFT_DC   24
#define TFT_RST  -1
#define TFT_BL   8
#define TOUCH_CS 9

#define LOAD_GLCD   // Font 1: original Adafruit 8 pixel font
#define LOAD_FONT2  // Font 2: small 16 pixel high font
#define LOAD_FONT4  // Font 4: medium 26 pixel high font
#define LOAD_FONT6  // Font 6: large 48 pixel font
#define LOAD_FONT7  // Font 7: 7 segment 48 pixel font
#define LOAD_FONT8  // Font 8: 75 pixel font
#define LOAD_GFXFF  // FreeFonts
#define SMOOTH_FONT

#define SPI_FREQUENCY       40000000
#define SPI_READ_FREQUENCY  20000000
#define SPI_TOUCH_FREQUENCY  2500000
