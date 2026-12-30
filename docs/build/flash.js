// Installs the firmware over USB (Web Serial). Written in small pieces: the M5Shark's USB chip sometimes goes quiet in the middle,
// then the page opens the port again and goes on with the piece that is missing.
{
  const sleep = ms => new Promise(r => setTimeout(r, ms)), PIECE = 0x10000, TRIES = 60;
  const button = $('#install'), watch = $('#watch'), stop = $('#stop'), stat = $('#stat'), logs = $('#log'), how = $('#how'), g = $('#burn').getContext('2d'), skull = picture('img/skull.png');
  const say = t => { stat.textContent = t; }, log = t => { logs.textContent = (logs.textContent + t).slice(-30000); logs.scrollTop = logs.scrollHeight; };
  const terminal = { clean() {}, write: log, writeLine: t => log(t + '\n') };
  let demo = null, note = '', share = 0, word = 'READY', busy = false, halt = false, job = null, port = null, loader = null, wire = null, lib = null, code = null, plugged = () => {}, pulse = 0, drop = () => {};

  function paint() {                                                    // the skull fills from the chin up
    g.fillStyle = '#000'; g.fillRect(0, 0, 240, 320); g.imageSmoothingEnabled = false;
    g.globalAlpha = busy || share ? .28 : 1; g.drawImage(skull, 0, -24); g.globalAlpha = 1;
    const top = Math.round(253 - 246 * share); if (share) g.drawImage(skull, 0, top + 24, 240, 254 - top, 0, top, 240, 254 - top);
    for (let i = 0; i < 24; i++) { g.fillStyle = i < Math.floor(share * 24 + .001) ? COL.accent : COL.edge; g.fillRect(12 + i * 9, 268, 7, 10); }
    write(g, word, 12, 290, 2, COL.accent); write(g, busy || share ? `${Math.floor(share * 100)}%` : FW.version, 228, 290, 2, COL.accent, 1);
  }
  Promise.all([skull.ready, letters.ready]).then(paint);
  const burn = (w, s = share) => { word = w; share = s; pulse = Date.now(); paint(); };
  const todo = $$('#todo li'), step = n => todo.forEach((l, i) => l.className = i === n ? 'now' : '');
  const again = () => { burn('WAITING'); say(share ? `The connection stopped at ${Math.floor(share * 100)}%. Unplug the M5Shark and plug it in again. The page goes on by itself.` : 'No answer yet. Check that the M5Shark is switched on, then unplug it and plug it in again.'); };

  function md5(d) {
    const K = md5.K ||= Uint32Array.from({ length: 64 }, (_, i) => Math.floor(Math.abs(Math.sin(i + 1)) * 2 ** 32)), S = [7, 12, 17, 22, 5, 9, 14, 20, 4, 11, 16, 23, 6, 10, 15, 21], n = d.length, blocks = (n + 8 >>> 6) + 1, M = new Uint32Array(blocks * 16), r = [0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476];
    for (let i = 0; i < n; i++) M[i >> 2] |= d[i] << i % 4 * 8; M[n >> 2] |= 0x80 << n % 4 * 8; M[blocks * 16 - 2] = n * 8;
    for (let b = 0; b < blocks; b++) { let [A, B, C, D] = r; for (let i = 0; i < 64; i++) { let F, k; if (i < 16) { F = B & C | ~B & D; k = i; } else if (i < 32) { F = D & B | ~D & C; k = (5 * i + 1) % 16; } else if (i < 48) { F = B ^ C ^ D; k = (3 * i + 5) % 16; } else { F = C ^ (B | ~D); k = 7 * i % 16; } F = F + A + K[i] + M[b * 16 + k] >>> 0; A = D; D = C; C = B; const s = S[(i >> 4) * 4 + i % 4]; B = B + (F << s | F >>> 32 - s) >>> 0; } r[0] += A; r[1] += B; r[2] += C; r[3] += D; for (let i = 0; i < 4; i++) r[i] >>>= 0; }
    return r.flatMap(v => [0, 8, 16, 24].map(s => (v >>> s & 255).toString(16).padStart(2, '0'))).join('');
  }
  const sha = async d => [...new Uint8Array(await crypto.subtle.digest('SHA-256', d))].map(b => b.toString(16).padStart(2, '0')).join('');
  async function files() {                                              // load and check every file before anything is written
    if (code) return code; const out = {};
    for (const f of FW.files) { const r = await fetch(FW.dir + f.file); if (!r.ok) throw new Error(`The file ${f.file} could not be loaded.`); const d = new Uint8Array(await r.arrayBuffer()); if (await sha(d) !== f.sha256) throw new Error(`The file ${f.file} is damaged. Reload the page and try again.`); out[f.file] = d; log(`${f.file}: ${d.length} bytes, checked\n`); }
    return code = out;
  }
  async function close() { try { await Promise.race([wire?.disconnect(), sleep(2500)]); } catch {} wire = loader = null; }
  async function open(baud) {
    const { ESPLoader, Transport, CustomReset } = lib; wire = new Transport(port, false);
    const reset = d => `D0|R1|W120|D1|R0|W${d}|D0`;                      // the timing that works with the CH340 on this board
    loader = new ESPLoader({ transport: wire, baudrate: baud, romBaudrate: 115200, terminal, debugLogging: false, resetConstructors: { classicReset: (t, d) => new CustomReset(t, reset(Math.max(d, 50) + 100)) } });
    return loader.main('default_reset');
  }
  const wrong = new Error(), keep = new Error(); let sure = false;
  // What is on the M5Shark now? Every build carries its own fingerprint, so a newer or a test build is never replaced without asking, even when its number is the same.
  async function installed(mine) {
    const page = async at => { const d = await alive(loader.readFlash(at, 0x1000, () => { pulse = Date.now(); })); if (d.length !== 0x1000) throw new Error('The answer was too short.'); return d; }, u32 = (d, o) => new DataView(d.buffer, d.byteOffset).getUint32(o, true);
    const [a, b] = [await page(0xe000), await page(0xf000)].map(d => { const n = u32(d, 0), state = u32(d, 24); return n === 0xffffffff || state === 3 || state === 4 ? 0 : n; }), slot = Math.max(a, b) ? (Math.max(a, b) - 1) % 2 : 0;     // two places for firmware: which one starts
    let at = 0x10000; if (slot) { const t = await page(0x8000); for (let o = 0; o < 0xC00 && t[o] === 0xAA && t[o + 1] === 0x50; o += 32) if (t[o + 2] === 0 && t[o + 3] === 0x11) at = u32(t, o + 4); }
    const app = new Uint8Array(0x2000); app.set(await page(at)); app.set(await page(at + 0x1000), 0x1000); if (app[0] !== 0xE9 || u32(app, 0x20) !== 0xABCD5432) return '';
    if (app.subarray(0xB0, 0xD0).every((v, i) => v === mine[0xB0 + i])) return '';
    const has = +(/(?:^|[^A-Za-z0-9])R(\d{3})(?![A-Za-z0-9])/.exec(Array.from(app, c => String.fromCharCode(c)).join(''))?.[1] || 0), own = +FW.version.slice(1); log(`On the device: ${has ? 'R' + has : 'other firmware'}, place ${slot + 1}\n`);
    return has > own ? `This M5Shark has R${has}, which is newer than ${FW.version}.` : has === own ? `This M5Shark has another ${FW.version} than the public one, probably a newer test version.` : '';
  }
  async function check(mine) {
    for (let i = 0; ; i++) try { return await installed(mine); } catch (e) { log(`${e.message || e}\n`); await close(); await connect(); if (i) return 'The page could not read which version is on this M5Shark.'; }
  }
  const restart = async () => { await wire.setDTR(false); await wire.setRTS(true); await sleep(150); await wire.setRTS(false); };
  async function connect() {                                            // also after the cable was pulled out
    for (let i = 0; i < TRIES; i++) {
      if (halt) throw new Error('stopped');
      try { const chip = await open(i % 2 ? 115200 : 460800); if (!/C5/i.test(chip)) { wrong.message = `This is a ${chip.split(' (')[0]}, not an M5Shark V8. Nothing was written.`; throw wrong; } return; }
      catch (e) {
        await close(); if (e === wrong) throw e; log(`${e.message || e}\n`); if (halt) throw new Error('stopped');
        if (i === 0) again();
        await Promise.race([sleep(i ? 1500 : 300), new Promise(r => { plugged = r; })]);
        const open_ = await navigator.serial.getPorts(), a = port.getInfo?.() || {}; if (!open_.includes(port)) port = open_.find(p => p.getInfo().usbVendorId === a.usbVendorId && p.getInfo().usbProductId === a.usbProductId) || port;
      }
    }
    throw new Error('The M5Shark does not answer. Try another cable or another USB port, then press the button again.');
  }
  function alive(work) {                                                // gives up when the cable is pulled or nothing moves for 8 seconds
    work.catch(() => {}); let t; pulse = Date.now();
    const quiet = new Promise((_, no) => { drop = () => no(new Error('The cable was pulled out.')); t = setInterval(() => { const s = Date.now() - pulse; if (s > 8000) no(new Error('Nothing moved for 8 seconds.')); else if (s > 3000 && !halt) say(`It went quiet at ${Math.floor(share * 100)}%. Waiting a moment …`); }, 500); });
    quiet.catch(() => {}); return Promise.race([work, quiet]).finally(() => { clearInterval(t); drop = () => {}; });
  }
  function plan(wipe, code) {                                           // the start selector comes last, so a half-written firmware is never chosen
    const list = []; for (const f of FW.files) { const d = code[f.file]; for (let o = 0; o < d.length; o += PIECE) list.push({ name: f.name, at: f.at + o, data: d.subarray(o, o + PIECE) }); }
    return { wipe, wiped: false, list, next: 0, size: list.reduce((n, p) => n + p.data.length, 0), done: 0 };
  }
  async function install() {
    if (busy) return; demo = null; step(0); halt = false; const wipe = $('input[value=wipe]').checked;
    try { port = await navigator.serial.requestPort({ filters: [{ usbVendorId: 0x1a86 }, { usbVendorId: 0x303a }, { usbVendorId: 0x10c4 }] }); }
    catch (e) { say(e.name === 'NotFoundError' ? 'No port chosen. If the list was empty, check the cable and the power button.' : 'The browser did not allow USB on this page.'); return; }
    const asked = sure; sure = false; busy = true; watch.disabled = button.disabled = how.disabled = true; stop.hidden = false; const leave = e => e.preventDefault(); addEventListener('beforeunload', leave);
    try {
      say('Loading the firmware …'); burn('LOADING'); lib ||= await import(new URL(FW.lib, document.baseURI).href); const data = await files();
      if (!job || job.wipe !== wipe) job = plan(wipe, data); share = job.done / job.size;
      say('Connecting to the M5Shark …'); burn('CONNECT'); step(1); await connect();
      if (!asked && !job.done && !job.wiped) { say('Looking at the version on the M5Shark …'); const has = await check(data[FW.files.find(f => f.at === 0x10000).file]); if (has) { await restart(); job = null; sure = true; keep.message = `${has} Nothing was changed. Installing ${FW.version} replaces it, and functions that ${FW.version} does not have are gone.`; throw keep; } }
      if (job.wipe && !job.wiped) { say('Wiping the M5Shark. This takes a moment …'); burn('WIPING'); await loader.eraseFlash(); job.wiped = true; }
      while (job.next < job.list.length) {
        const p = job.list[job.next]; if (halt) throw new Error('stopped'); say(`Writing the ${p.name}. Leave the cable in.`); burn('WRITING'); step(2);
        try {
          await alive(loader.writeFlash({ fileArray: [{ data: p.data, address: p.at }], flashMode: 'keep', flashFreq: 'keep', flashSize: 'keep', eraseAll: false, compress: true, calculateMD5Hash: md5, reportProgress: (_, a, b) => burn('WRITING', (job.done + p.data.length * .98 * a / b) / job.size) }));
          job.next++; job.done += p.data.length; burn('WRITING', job.done / job.size);
        } catch (e) { log(`${e.message || e}\n`); share = job.done / job.size; await close(); await connect(); }
      }
      await restart(); job = null; burn('DONE', 1); say(`Done. ${FW.version} is installed and checked, and the M5Shark starts again now.`);
    } catch (e) {
      const begun = job && (job.done || job.wiped), at = begun ? ' Press the button again to go on from here.' : '';
      if (e === keep) { burn('READY', 0); say(e.message); } else if (halt) { burn('STOPPED'); say(begun ? `Stopped at ${Math.floor(share * 100)}%. The M5Shark does not start until the firmware is complete. Press the button again to go on from here.` : 'Stopped. Nothing was written.'); } else { burn('STOPPED'); say((e.message || String(e)) + at); log(`${e.stack || e}\n`); }
    }
    step(-1); await close(); busy = false; watch.disabled = false; button.disabled = how.disabled = false; stop.hidden = true; button.textContent = job?.done || job?.wiped ? 'Go on' : sure ? 'Install anyway' : `Install ${FW.version}`; paint(); if (sure) stat.scrollIntoView({ block: 'nearest' }); removeEventListener('beforeunload', leave);
  }
  // a demo of the same screen, without a device
  const idle = stat.textContent;
  watch.onclick = async () => {
    if (busy) return; const me = demo = {}, on = () => demo === me && !busy, wait = async ms => { await sleep(ms); if (!on()) throw 0; }; watch.textContent = 'Start again';
    const real = share; try {
      say('Demo, nothing is installed. First you plug it in.'); step(0); burn('READY', 0); await wait(1500); say('Demo, nothing is installed. You press Install and choose the port.'); step(1); burn('CONNECT', 0); await wait(1700);
      say('Demo, nothing is installed. The skull fills while the firmware is written.'); step(2); for (let i = 0; i <= 100; i++) { burn('WRITING', i / 100); await wait(calm ? 25 : 55); }
      say('Demo, nothing is installed. Now the M5Shark would start again.'); burn('DONE', 1); await wait(3500); step(-1); burn('READY', 0); say(note || idle); watch.textContent = 'Watch a demo'; demo = null;
    } catch { if (demo === null || busy) { share = real; watch.textContent = 'Watch a demo'; } }
  };
  button.onclick = install; stop.onclick = () => { halt = true; plugged(); say('Stopping …'); };
  const policy = document.permissionsPolicy || document.featurePolicy, framed = 'serial' in navigator && policy && !policy.allowsFeature('serial');
  if (!('serial' in navigator) || framed) { button.hidden = how.hidden = true; watch.classList.add('full'); say(note = framed ? 'This preview cannot use USB, so the Install button is hidden here. It is there when the page has its own website. The demo works everywhere.' : 'This browser cannot use USB. Open the page in Chrome or Edge on a computer to install. The demo works everywhere.'); }
  else { navigator.serial.addEventListener('connect', () => plugged()); navigator.serial.addEventListener('disconnect', () => { if (busy) { drop(); again(); } }); }
}
