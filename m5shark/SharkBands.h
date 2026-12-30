#pragma once
#include <TFT_eSPI.h>
#include <esp_heap_caps.h>

// Flicker-free drawing for boards without PSRAM. A full 240x234 picture needs
// 112 KB, which starves Bluetooth and Wi-Fi. This draws the same picture in
// horizontal bands through a smaller buffer. draw() must paint the same thing
// each time it is called within one frame.
class SharkBands {
  public:
    TFT_eSprite spr;
    explicit SharkBands(TFT_eSPI* tft) : spr(tft) {
      spr.setColorDepth(16);
      spr.setTextFont(1);   // also clears the free-font pointer, which TFT_eSPI leaves unset
    }
    ~SharkBands() { end(); }

    // Fewest bands that still leave `reserve` bytes free; never fewer than `least`.
    bool begin(int16_t w, int16_t h, uint8_t least, size_t reserve) {
      end();
      const uint32_t caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
      for (uint8_t n : {1, 2, 3, 4, 6, 8}) {
        if (n < least) continue;
        const int16_t bh = (h + n - 1) / n;
        const size_t need = (size_t)w * bh * 2 + 64;
        if (!psramFound() && (heap_caps_get_largest_free_block(caps) < need ||
                              heap_caps_get_free_size(caps) < need + reserve)) continue;
        if (!spr.createSprite(w, bh)) continue;
        w_ = w; h_ = h; bh_ = bh; bands = n;
        return true;
      }
      return false;
    }

    template <class Draw> void frame(int16_t x, int16_t y, Draw draw) {
      for (int16_t off = 0; bh_ && off < h_; off += bh_) {
        // Clear without a viewport: fillSprite() clears viewport-height rows
        // when the origin is 0, which would run past a band's buffer.
        spr.resetViewport();
        spr.fillSprite(TFT_BLACK);
        spr.setViewport(0, -off, w_, h_, true);
        draw();
        spr.resetViewport();
        const int16_t rows = h_ - off;
        if (rows >= bh_) spr.pushSprite(x, y + off);
        else spr.pushSprite(x, y + off, 0, 0, w_, rows);
      }
    }

    void end() { if (bh_) spr.deleteSprite(); bh_ = 0; bands = 0; }
    uint8_t bands = 0;

  private:
    int16_t w_ = 0, h_ = 0, bh_ = 0;
};
