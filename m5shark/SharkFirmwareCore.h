#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// New firmware arriving from the phone app, free of Arduino so tools/link_test
// can run it on a computer. The bytes go to the slot that is not in use; the
// device switches over only after the whole image was checked. Until then, and
// after any problem, it keeps the firmware it has.
namespace sharkfw {

// The real one writes to flash. Everything returns false when it failed.
struct Port {
  virtual bool begin(uint32_t size) = 0;
  virtual bool write(const uint8_t* d, size_t n) = 0;
  virtual void sum(uint8_t out[32]) = 0;             // SHA-256 of everything written
  virtual bool finish() = 0;                         // check the image and start from it next time
  virtual void abort() = 0;
  virtual ~Port() {}
};

constexpr uint32_t QUIET_MS = 120000;                // give up when the phone stays away this long
constexpr uint32_t SMALLEST = 65536;

class Update {
  public:
    // chip: the number in the image header. mark: text every firmware with the phone link holds.
    Update(Port& p, uint16_t chip, const char* mark) : port(p), chip(chip), mark(mark), mark_n(strlen(mark)) {}

    bool open = false, done = false;
    uint32_t size = 0, got = 0, at = 0;

    // 200: go on from `got`. The same file again continues where it stopped.
    uint16_t begin(uint32_t n, const char* hex, uint32_t room, uint32_t now) {
      uint8_t s[32];
      if (!sha(hex, s) || n < SMALLEST) return 400;
      if (n > room) return 413;
      if (done) return 409;
      at = now;
      if (open && n == size && !memcmp(s, want, 32)) return 200;
      stop();
      if (!port.begin(n)) return 500;
      memcpy(want, s, 32); size = n; got = 0; kept = 0; marked = false; open = true;
      return 200;
    }

    uint16_t put(uint32_t off, const uint8_t* d, size_t n, uint32_t now) {
      if (!open) return 409;
      if (!n || off > size || n > size - off) return 400;
      if (off + n == got) { at = now; return 200; }  // came twice: the answer got lost
      if (off != got) return 409;
      if (!off && (n < 16 || d[0] != 0xE9 || (d[12] | d[13] << 8) != chip)) { stop(); return 415; }
      look(d, n);
      if (!port.write(d, n)) { stop(); return 500; }
      got += n; at = now;
      return 200;
    }

    uint16_t end() {
      if (!open || got != size) return 409;
      uint8_t s[32]; port.sum(s);
      if (memcmp(s, want, 32)) { stop(); return 422; }
      if (!marked) { stop(); return 415; }
      if (!port.finish()) { stop(); return 422; }
      open = false; done = true;
      return 200;
    }

    void stop() { if (open) port.abort(); open = false; size = got = 0; }
    bool quiet(uint32_t now) const { return open && now - at > QUIET_MS; }
    int percent() const { return size ? (int)((uint64_t)got * 100 / size) : 0; }

  private:
    static bool sha(const char* h, uint8_t* out) {
      if (!h || strlen(h) != 64) return false;
      for (int i = 0; i < 64; i++) {
        const char c = h[i];
        const int v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
        if (v < 0) return false;
        out[i / 2] = i & 1 ? out[i / 2] | v : v << 4;
      }
      return true;
    }
    bool holds(const uint8_t* d, size_t n) const {
      for (size_t i = 0; i + mark_n <= n; i++) if (d[i] == (uint8_t)mark[0] && !memcmp(d + i, mark, mark_n)) return true;
      return false;
    }
    // Finds the mark, also when it is cut by two blocks.
    void look(const uint8_t* d, size_t n) {
      if (marked) return;
      uint8_t seam[2 * sizeof(tail)];
      const size_t k = n < mark_n - 1 ? n : mark_n - 1;
      memcpy(seam, tail, kept); memcpy(seam + kept, d, k);
      marked = holds(seam, kept + k) || holds(d, n);
      const size_t all = kept + k, keep = n >= mark_n - 1 ? mark_n - 1 : (all < mark_n - 1 ? all : mark_n - 1);
      if (n >= mark_n - 1) memcpy(tail, d + n - keep, keep); else memcpy(tail, seam + all - keep, keep);
      kept = keep;
    }
    Port& port; const uint16_t chip; const char* const mark; const size_t mark_n;
    uint8_t want[32], tail[40]; size_t kept = 0; bool marked = false;
};

}
