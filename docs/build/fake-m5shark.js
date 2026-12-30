// A pretend M5Shark for testing flash.js without a device: an ESP32-C5 boot loader and stub behind a CH340, as a Web Serial port.
// In the console: const f = await import('/build/fake-m5shark.js'); f.install({freezeAt: 900000, unplugAt: 2000000})
export function md5(d) {
  const add = (a, b) => (a + b) | 0, rol = (n, c) => n << c | n >>> 32 - c, T = [...Array(64)].map((_, i) => (Math.abs(Math.sin(i + 1)) * 4294967296) | 0 || Math.floor(Math.abs(Math.sin(i + 1)) * 4294967296) | 0);
  const m = new Uint8Array((d.length + 72 >> 6) << 6); m.set(d); m[d.length] = 128; const v = new DataView(m.buffer); v.setUint32(m.length - 8, d.length << 3, true); v.setUint32(m.length - 4, d.length >>> 29, true);
  let a = 1732584193, b = -271733879, c = -1732584194, e = 271733878; const R = [[7, 12, 17, 22], [5, 9, 14, 20], [4, 11, 16, 23], [6, 10, 15, 21]];
  for (let o = 0; o < m.length; o += 64) { const s = [a, b, c, e]; for (let i = 0; i < 64; i++) { const r = i >> 4, f = [b & c | ~b & e, e & b | ~e & c, b ^ c ^ e, c ^ (b | ~e)][r], k = [i, 5 * i + 1, 3 * i + 5, 7 * i][r] & 15; const t = add(add(a, f), add(T[i], v.getInt32(o + k * 4, true))); a = e; e = c; c = b; b = add(b, rol(t, R[r][i & 3])); } a = add(a, s[0]); b = add(b, s[1]); c = add(c, s[2]); e = add(e, s[3]); }
  const out = new Uint8Array(16), w = new DataView(out.buffer); [a, b, c, e].forEach((x, i) => w.setInt32(i * 4, x, true)); return out;
}
export const dev = { flash: new Uint8Array(0x800000).fill(0xAA), log: [], mode: 'app', written: 0, opened: 0, bauds: [] };
const u32 = n => [n & 255, n >>> 8 & 255, n >>> 16 & 255, n >>> 24 & 255];
class Port extends EventTarget {
  constructor(opt) { super(); this.opt = opt; this.dtr = this.rts = false; this.readable = this.writable = null; }
  getInfo() { return { usbVendorId: 0x1a86, usbProductId: 0x7523 }; }
  async open({ baudRate }) { if (this.gone) throw new DOMException('Failed to open serial port.', 'NetworkError'); if (this.readable) throw new DOMException('already open', 'InvalidStateError'); dev.opened++; dev.bauds.push(baudRate); this.buf = []; this.esc = false; const self = this;
    this.readable = new ReadableStream({ start(c) { self.out = c; } }); this.writable = new WritableStream({ write(d) { return self.input(d); } }); }
  async close() { this.out = null; this.readable = this.writable = null; }
  async setSignals(s) { if (this.gone) throw new DOMException('gone', 'NetworkError'); if ('dataTerminalReady' in s) this.dtr = s.dataTerminalReady; if ('requestToSend' in s) { const was = this.rts; this.rts = s.requestToSend; if (was && !this.rts) { dev.mode = this.dtr || dev.boot0 ? 'rom' : 'app'; if (!this.dtr) { clearTimeout(this.t); } dev.frozen = false; dev.log.push('reset:' + dev.mode); if (dev.mode === 'app') this.say('ESP-ROM:esp32c5\r\nrst:0x1 (POWERON)\r\n'); } } if (this.dtr && this.rts === false && dev.mode === 'app') { dev.mode = 'rom'; } }
  async getSignals() { return {}; }
  say(t) { this.out?.enqueue(new TextEncoder().encode(t)); }
  frame(a) { const o = [0xC0]; for (const b of a) b === 0xC0 ? o.push(0xDB, 0xDC) : b === 0xDB ? o.push(0xDB, 0xDD) : o.push(b); o.push(0xC0); this.out?.enqueue(new Uint8Array(o)); }
  answer(op, val = 0, data = [], bad = 0) { const st = dev.mode === 'stub' ? [bad, 0] : [bad, 0, 0, 0], n = data.length + st.length; this.frame([1, op, n & 255, n >> 8, ...u32(val), ...data, ...st]); }
  async input(d) { if (this.gone) throw new DOMException('The device has been lost.', 'NetworkError'); if (dev.mode === 'app' || dev.frozen) return;
    for (const b of d) { if (b === 0xC0) { if (this.buf.length) { const p = this.buf; this.buf = []; await this.command(p); } } else if (this.esc) { this.buf.push(b === 0xDC ? 0xC0 : 0xDB); this.esc = false; } else if (b === 0xDB) this.esc = true; else this.buf.push(b); } }
  async command(p) {
    if (p.length === 4) return;                                          // "got it" while the memory is read
    if (p[0] !== 0 || dev.frozen) return; const op = p[1], n = p[2] | p[3] << 8, body = p.slice(8), r = i => (body[i] | body[i + 1] << 8 | body[i + 2] << 16 | body[i + 3] << 24) >>> 0; if (body.length !== n) { dev.log.push('short packet ' + op); return; }
    if (op === 8) { for (let i = 0; i < 8; i++) this.answer(8, dev.mode === 'stub' ? 0 : 0x20120707); return; }
    if (op === 0x0A) return this.answer(op, r(0) === 0x60003058 ? 0x1740c8 : 0);                        // flash id sits in W0
    if (op === 0x14) return dev.wrong ? this.answer(op, 0, [...u32(0), 0, ...Array(7).fill(0), ...u32(9), ...u32(0)]) : this.answer(op, 0, [...u32(0), 0, ...Array(7).fill(0), ...u32(23), ...u32(0)]);
    if (op === 6) { this.answer(op); dev.mode = 'stub'; this.frame([...'OHAI'].map(c => c.charCodeAt())); return; }
    if (op === 0xD0) { dev.flash.fill(0xFF); dev.log.push('erase'); return this.answer(op); }
    if (op === 0x10) { this.z = { size: r(0), blocks: r(4), at: r(12), parts: [] }; return this.answer(op); }
    if (op === 0x11) { const len = r(0), data = body.slice(16); let c = 0xEF; for (const b of data) c ^= b; if (data.length !== len || c !== p[4]) { dev.log.push('checksum'); return this.answer(op, 0, [], 1); }
      this.z.parts.push(Uint8Array.from(data)); dev.wire = (dev.wire || 0) + len;
      if (dev.freezeAt && dev.written > dev.freezeAt) { dev.freezeAt = 0; dev.frozen = true; dev.log.push('FROZEN at ' + dev.written); return; }
      if (dev.unplugAt && dev.written > dev.unplugAt) { dev.unplugAt = 0; this.pull(); return; }
      if (r(4) === this.z.blocks - 1) { const out = new Uint8Array(await new Response(new Blob(this.z.parts).stream().pipeThrough(new DecompressionStream('deflate'))).arrayBuffer()); if (out.length !== this.z.size) dev.log.push('size ' + out.length + '/' + this.z.size); dev.flash.set(out, this.z.at); dev.written += out.length; dev.log.push(`w ${this.z.at.toString(16)} ${out.length}`); }
      return this.answer(op); }
    if (op === 0xD2) { if (dev.deaf-- > 0) { dev.log.push('no read'); return; } const at = r(0), size = r(4); dev.log.push(`r ${at.toString(16)} ${size}`); this.answer(op); for (let o = 0; o < size; o += 4096) this.frame(dev.flash.subarray(at + o, at + Math.min(size, o + 4096))); this.frame(md5(dev.flash.subarray(at, at + size))); return; }
    if (op === 0x13) { const at = r(0), size = r(4), h = md5(dev.flash.subarray(at, at + size)); return this.answer(op, 0, dev.lie-- > 0 ? [...h].reverse() : [...h]); }
    return this.answer(op);
  }
  pull() { dev.log.push('UNPLUGGED at ' + dev.written); this.gone = true; try { this.out?.error(new DOMException('The device has been lost.', 'NetworkError')); } catch {} fake.ports = []; dev.mode = 'app'; fake.dispatchEvent(new Event('disconnect')); setTimeout(() => { fake.ports = [new Port()]; dev.log.push('plugged in again'); fake.dispatchEvent(new Event('connect')); }, dev.away || 4000); }
}
export const fake = Object.assign(new EventTarget(), { ports: [new Port()], async getPorts() { return this.ports; }, async requestPort(o) { this.asked = o; if (!this.ports.length) throw new DOMException('No port selected by the user.', 'NotFoundError'); return this.ports[0]; } });
export function install(opt = {}) { Object.assign(dev, opt); Object.defineProperty(navigator, 'serial', { value: fake, configurable: true }); return dev; }

// puts a firmware on the pretend device: put('R159', 0) = the public one, put('R160', 9) = another build, in the second place when slot is 1
export async function put(name, print, slot = 0) {
  const get = async f => new Uint8Array(await (await fetch(new URL('../flash/r159/' + f, import.meta.url))).arrayBuffer()), app = (await get('m5shark.bin')).slice(0, 0x2000), i = new TextDecoder('latin1').decode(app).indexOf('R159'); if (print) app.fill(print, 0xB0, 0xD0); [...name].forEach((c, n) => { app[i + n] = c.charCodeAt(0); });
  dev.flash.set(await get('partitions.bin'), 0x8000); dev.flash.fill(0xFF, 0xe000, 0x10000); if (slot) dev.flash.set([2, 0, 0, 0], 0xf000); dev.flash.set(app, slot ? 0x380000 : 0x10000);
}
