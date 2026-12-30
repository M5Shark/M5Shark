#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <atomic>

// The Bluetooth phone link's wire format, free of Arduino so tools/link_test
// can run it on a computer against the iPhone app's own code.
//
// Every packet:  [message id][packet number] data...
// Phone -> M5Shark, whole message:  [length u16] "G /api/status\n"
//                                   [length u16] "P /api/nav a=10\n"
//                                   [length u16] "P /api/put name=x&off=0...\n" raw bytes
// M5Shark -> phone, whole message:  [status u16][length u32] body
// Numbers are little endian. One question at a time; packet numbers wrap at 256.
namespace sharklink {

constexpr size_t REQ_MAX = 2304;      // header line plus one upload block
constexpr size_t BLOCK   = 1920;      // file bytes per upload message
constexpr size_t PART    = 3072;      // file bytes per download message
constexpr uint32_t STALE_MS = 4000;   // the phone has given up on it by then

// Filled by the Bluetooth task, emptied by the main task. `ready` hands it over.
struct Inbox {
  uint8_t buf[REQ_MAX + 1];
  size_t need = 0, got = 0;
  uint8_t id = 0, next = 0;
  bool open = false;
  uint32_t at = 0;
  std::atomic<bool> ready{false};

  void reset() { open = false; ready.store(false); }
  void packet(const uint8_t* d, size_t n, uint32_t now) {
    if (ready.load() || n < 2) return;                  // still busy with the last one
    if (d[1] == 0 && (!open || d[0] != id)) {
      if (n < 4) return;
      need = d[2] | (d[3] << 8); got = 0; id = d[0]; next = 0;
      open = need > 0 && need <= REQ_MAX;
      d += 2; n -= 2;                                   // now looks like a later packet
    } else if (!open || d[0] != id || d[1] != next) { open = false; return; }
    if (!open) return;
    n -= 2; d += 2;
    if (got + n > need) { open = false; return; }
    memcpy(buf + got, d, n); got += n; next++;
    if (got == need) { buf[got] = 0; at = now; open = false; ready.store(true); }
  }
};

struct Request {
  char method = 0;                    // 'G' or 'P'
  char* path = nullptr;
  char* form = nullptr;               // "a=1&b=2", still percent-encoded
  const uint8_t* data = nullptr;
  size_t size = 0;
};

// Splits the message in place. False when it is not a request.
inline bool parse(uint8_t* b, size_t n, Request& r) {
  uint8_t* nl = (uint8_t*)memchr(b, '\n', n);
  if (!nl || nl - b < 3 || (b[0] != 'G' && b[0] != 'P') || b[1] != ' ' || b[2] != '/') return false;
  *nl = 0;
  if (memchr(b, 0, nl - b)) return false;
  r.method = (char)b[0]; r.path = (char*)b + 2;
  char* sp = strchr(r.path, ' ');
  if (sp) { *sp = 0; r.form = sp + 1; } else r.form = (char*)nl;
  r.data = nl + 1; r.size = n - (nl + 1 - b);
  return true;
}

inline int hex(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }

// Decodes one form value into `out`. False when missing, too long or not text.
inline bool value(const char* form, const char* name, char* out, size_t cap) {
  const size_t nl = strlen(name);
  for (const char* p = form; p && *p; p = strchr(p, '&') ? strchr(p, '&') + 1 : nullptr) {
    if (strncmp(p, name, nl) || p[nl] != '=') continue;
    size_t k = 0;
    for (p += nl + 1; *p && *p != '&'; p++) {
      char c = *p;
      if (c == '%') { const int a = hex(p[1]), b = a < 0 ? -1 : hex(p[2]); if (b < 0) return false; c = (char)(a * 16 + b); p += 2; }
      if (!c || k + 1 >= cap) return false;
      out[k++] = c;
    }
    out[k] = 0;
    return true;
  }
  return false;
}

// Cuts one answer into packets. send(bytes, count) returns false to give up.
template <class Send>
bool reply(uint8_t id, uint16_t status, const uint8_t* body, uint32_t len, size_t mtu, Send send) {
  uint8_t p[256];
  if (mtu > sizeof(p)) mtu = sizeof(p);
  if (mtu < 20) return false;
  size_t n = 2; uint32_t off = 0; uint8_t num = 0;
  p[n++] = status; p[n++] = status >> 8;
  for (int i = 0; i < 4; i++) p[n++] = len >> (8 * i);
  do {
    p[0] = id; p[1] = num++;
    const size_t k = len - off < mtu - n ? len - off : mtu - n;
    if (k) memcpy(p + n, body + off, k);
    if (!send(p, n + k)) return false;
    off += k; n = 2;
  } while (off < len);
  return true;
}

}
