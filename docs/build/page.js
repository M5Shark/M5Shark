const $ = (s, r = document) => r.querySelector(s), $$ = (s, r = document) => [...r.querySelectorAll(s)];
const calm = matchMedia('(prefers-reduced-motion: reduce)').matches, phone = matchMedia('(max-width:680px)');
const picture = src => { const i = new Image(); i.ready = new Promise(r => { i.onload = i.onerror = r; }); i.src = src; return i; };
const sheet = picture('img/screens.png'), letters = picture('img/letters.png'), COL = DATA.col, MENU = DATA.menus, AT = DATA.at;
const spot = i => [i % DATA.w * 240, Math.floor(i / DATA.w) * 320];
const tile = k => [4 + 118 * (k % 2), 40 + 56 * (k >> 1), 114, 51];
const where = {};                                                       // tool name -> its place in the menu
for (const [id, m] of Object.entries(MENU)) m.t.forEach((t, i) => { if (t[0] !== 'back' && !where[t[1]]) where[t[1]] = [id, i >> 3, i & 7]; });
const info = { body: ['WiFi Body', 'A figure walks when somebody moves. It reads changes in the Wi‑Fi signal, it does not see a picture.'], waves: ['3D Waves', 'The last three seconds of the signal as a moving net.'], breath: ['Breathing', 'An estimate when one person sits still. Not a medical device.'], heat: ['3D Heatmap', 'The same net, filled in by how strong the change is.'], bars: ['3D Subcarriers', 'The 52 parts of the signal as columns.'],
  cam: ['Hidden Cam Finder', 'Looks for cameras that send over Wi‑Fi. Then the bar grows when you walk closer.'], tracker: ['Tracker Watch', 'Warns when an AirTag or another tag stays near you for ten minutes. The minutes run faster here.'], twin: ['Evil Twin Watch', 'Marks an open copy of a protected network, before you join it.'], newdev: ['New Device Alert', 'Looks through your own network every 30 seconds and tells you when somebody new joins.'], radar: ['WiFi Radar', 'The networks around you. The closer to the middle, the stronger the signal.'] };
const SCAN = { cam: 9.6, tracker: 8, twin: 8.1, newdev: 8.1 };          // the films begin at the interesting part; here is where the search starts
const FILMS = ['body', 'breath', 'waves', 'heat', 'bars'];                  // pictures of WiFi Sensing; the other films fill the whole screen
const RUNS = ['Safety Check', 'Games', 'Reboot'];                         // tools that work here without a film
let moving = !calm;                                                     // the Pause buttons
const inks = {};
function ink(color) {                                                   // the device's own letters in one colour
  if (!inks[color]) { const c = inks[color] = new OffscreenCanvas(letters.naturalWidth, letters.naturalHeight), g = c.getContext('2d'); g.drawImage(letters, 0, 0); g.globalCompositeOperation = 'source-in'; g.fillStyle = color; g.fillRect(0, 0, c.width, c.height); }
  return inks[color];
}
function write(g, text, x, y, font, color, side = 0) {                  // side: 0 left, .5 middle, 1 right
  const F = DATA.font[font], h = F[0]; let w = 0; for (const c of text) w += F[c.charCodeAt(0) - 31][2];
  x = Math.round(x - w * side); for (const c of text) { const [a, b, n] = F[c.charCodeAt(0) - 31]; g.drawImage(ink(color), a, b, n, h, x, y, n, h); x += n; }
}

class Shark {
  constructor(root, tell) {
    root.innerHTML = '<canvas width="240" height="320" aria-hidden="true"></canvas><video muted playsinline preload="auto" aria-hidden="true"></video><div class="keys"></div><i></i>';
    this.root = root; this.g = $('canvas', root).getContext('2d'); this.film = $('video', root); this.pad = $('.keys', root); this.dot = $('i', root); this.tell = tell; this.seen = false; this.mode = '';
    new IntersectionObserver(e => { this.seen = e.at(-1).isIntersecting; this.roll(); }, { threshold: .2 }).observe(root);
    for (const n of ['pointerenter', 'pointerdown', 'keydown']) root.addEventListener(n, () => { this.hand(); });
    this.pad.addEventListener('keydown', e => this.arrows(e));
  }
  hand() { last = this; if (this.script) { this.script = null; } this.used = true; }
  say(a, b, user) { this.tell?.(a, b, user); }
  copy(i, x = 0, y = 0, w = 240, h = 320) { const [a, b] = spot(i); this.g.drawImage(sheet, a + x, b + y, w, h, x, y, w, h); }
  set(mode, tool = '') { this.mode = mode; this.tool = tool; clearInterval(this.clock); clearTimeout(this.soon); this.on = this.force = false; this.film.style.display = 'none'; this.film.pause(); this.film.onended = null; this.mark?.(mode, tool); }
  keys(list) {
    const focus = this.pad.contains(document.activeElement);
    this.pad.replaceChildren(...list.map(([name, x, y, w, h, go, over]) => {
      const b = document.createElement('button'); b.type = 'button'; b.setAttribute('aria-label', name);
      b.style.cssText = `left:${x / 2.4}%;top:${y / 3.2}%;width:${w / 2.4}%;height:${h / 3.2}%`;
      b.onclick = () => { this.touch(x + w / 2, y + h / 2); go(true); };
      if (over) { b.onpointerenter = e => e.pointerType === 'mouse' && over(); b.onfocus = () => over(); }
      return b;
    }));
    if (focus) this.pad.firstChild?.focus({ preventScroll: true });
  }
  touch(x, y) { this.dot.style.left = x / 2.4 + '%'; this.dot.style.top = y / 3.2 + '%'; this.dot.className = ''; void this.dot.offsetWidth; this.dot.className = 'hit'; }

  menu(id, page = 0, pick = -1, quiet) {
    this.set('menu'); Object.assign(this, { id, page, pick }); const m = MENU[id], n = Math.min(8, m.t.length - page * 8);
    this.paint(); const list = [];
    for (let k = 0; k < n; k++) { const t = m.t[page * 8 + k]; list.push([t[1], ...tile(k), u => this.open(k, u), () => { if (this.pick !== k) { this.pick = k; this.paint(); this.name(t); } }]); }
    if (page > 0) list.push(['Previous page', 0, 266, 100, 54, () => this.menu(id, page - 1)]);
    if ((page + 1) * 8 < m.t.length) list.push(['Next page', 140, 266, 100, 54, () => this.menu(id, page + 1)]);
    this.keys(list); if (!quiet && pick >= 0) this.name(m.t[page * 8 + pick]);
  }
  paint() { const i = MENU[this.id].p + this.page * 2; this.copy(i); if (this.pick >= 0) this.copy(i + 1, ...tile(this.pick)); }
  name(t, user) { if (t[0] === 'back') return; this.say(t[1].replace(' (all-in-1)', ''), t[2], user); }
  open(k, user) {
    const id = this.id, t = MENU[id].t[this.page * 8 + k], go = t[0]; this.pick = k; this.paint(); this.name(t, user);
    if (!go && !RUNS.includes(t[1])) return;                                 // no picture of a screen we do not have
    clearTimeout(this.soon); this.soon = setTimeout(() => {
      if (go === 'back') { const up = MENU[id].up, [, p, s] = where[MENU[id].n]; this.menu(up, p, s, true); }
      else if (go.startsWith('film:')) this.show(go.slice(5));
      else if (go) this.menu(go);
      else if (t[1] === 'Games') this.games(); else if (t[1] === 'Reboot') this.start(); else this.check();
    }, 130);
  }
  to(name, quiet) { const w = where[name]; if (w) this.menu(...w, quiet); }
  back(name) { this.to(name, true); }
  arrows(e) {
    if (e.key === 'Escape' && this.mode !== 'boot') { const b = $$('button', this.pad).find(b => b.ariaLabel === 'Back'); if (b) { e.preventDefault(); b.click(); } return; }
    const d = { ArrowLeft: -1, ArrowRight: 1, ArrowUp: -2, ArrowDown: 2 }[e.key]; if (!d || this.mode !== 'menu') return;
    const b = $$('button', this.pad), n = b[b.indexOf(document.activeElement) + d]; e.preventDefault(); n?.focus();
  }

  play(src, x, y, w, h) { const v = this.film; v.style.cssText = `display:none;left:${x / 2.4}%;top:${y / 3.2}%;width:${w / 2.4}%;height:${h / 3.2}%`; this.on = true; if (v.dataset.src !== src) { v.dataset.src = src; v.src = src; } this.roll(); }
  roll() { const v = this.film; if (!this.on) return; if (this.seen && (moving || this.force || this.mode === 'boot')) { v.style.display = 'block'; v.play().catch(() => {}); } else v.pause(); }      // standing still, the picture behind the film shows
  show(name, user) {
    const own = FILMS.includes(name); this.set('film', info[name][0]); this.copy(AT[name]); this.film.loop = true; this.say(...info[name]); const back = () => this.back(info[name][0]), again = () => { this.force = this.on = true; this.film.currentTime = SCAN[name] || 0; this.roll(); };
    this.play(`img/${name}.mp4`, ...(own ? [0, 46, 240, 234] : [0, 0, 240, 320])); if (this.film.currentTime) this.film.currentTime = 0;
    this.keys(name === 'radar' ? [['Back', 0, 0, 240, 320, back]] : [['Back', 2, 276, 76, 44, back], own ? ['View: next picture', 82, 276, 76, 44, () => this.show(FILMS[(FILMS.indexOf(name) + 1) % 5])] : ['Start again', 82, 276, 76, 44, again], own ? ['Relearn: start again', 162, 276, 76, 44, again] : ['Stop or go on', 162, 276, 76, 44, () => { if (this.film.paused) { this.force = true; this.roll(); } else this.film.pause(); }]]);
  }
  start() {                                                             // the skull, the shark, then the menu
    this.set('boot'); this.g.fillStyle = '#000'; this.g.fillRect(0, 0, 240, 320); this.film.loop = false; this.say('Starting', 'A skull made of ones and zeros, then the shark.'); const done = () => { if (this.mode === 'boot') { this.menu('main'); this.say('Tap the screen', 'It works like the real one. Or choose a tool.'); this.ready?.(); } };
    this.soon = setTimeout(() => { this.film.onended = done; this.film.onerror = done; if (this.film.dataset.src === 'img/boot.mp4') this.film.currentTime = 0; this.play('img/boot.mp4', 0, 0, 240, 320); this.soon = setTimeout(() => this.film.currentTime < .1 && done(), 3500); }, 350);
    this.keys([['Skip the start', 0, 0, 240, 320, done]]);
  }

  check(auto) {
    this.set('check', 'Safety Check'); this.copy(AT.ready); if (!auto) this.say('Safety Check', 'Press START. It listens for 30 seconds, here it runs faster.');
    const idle = [['Back', 2, 276, 76, 44, () => this.back('Safety Check')], ['Start', 82, 276, 76, 44, () => this.listen()]]; this.keys(idle); if (auto) this.soon = setTimeout(() => this.listen(), 900);
  }
  listen() {
    this.set('check', 'Safety Check'); this.copy(AT.checking); this.say('Safety Check', 'Listens to Wi‑Fi and Bluetooth for 30 seconds, then gives one clear answer.'); let t = 0;
    const tick = () => { if (!this.seen) return; const left = 30 - t; this.g.fillStyle = COL.accent; this.g.fillRect(22, 216, 196 * t / 30, 12); this.g.fillStyle = '#000'; this.g.fillRect(80, 238, 80, 20); write(this.g, `${left} s`, 120, 240, 2, COL.accent, .5); if (t++ >= 30) this.answer(); };
    tick(); this.clock = setInterval(tick, 170);
    this.keys([['Back', 2, 276, 76, 44, () => this.back('Safety Check')], ['Stop', 162, 276, 76, 44, () => this.check()]]);
  }
  answer() {
    this.set('check', 'Safety Check'); this.found = !this.found; const f = !this.found; this.copy(f ? AT.found : AT.clear);
    this.say(f ? 'Look at this' : 'All clear', f ? 'An example: one thing that could be a camera. Hidden Cam Finder helps you walk closer to it.' : 'An example result: nothing found around you.');
    this.keys([['Back', 2, 276, 76, 44, () => this.back('Safety Check')], ['Start again', 82, 276, 76, 44, () => this.listen()]]);
  }

  games() { this.set('games', 'Games'); this.copy(AT.games); this.say('Games', 'Snake works here. All three are on the device.'); this.keys([['Snake', 6, 44, 228, 44, () => this.snake()], ['Back', 0, 276, 240, 44, () => this.back('Games')]]); }
  snake(robot) {                                                        // the same rules, sizes and speed as SharkGames.cpp
    this.set('snake', 'Games'); const g = this.g, W = 20, H = 18; let body = [[5, 8], [4, 8], [3, 8]], dir = 3, score = 0, food, dead = false;
    const D = [[0, -1], [0, 1], [-1, 0], [1, 0]], on = (x, y) => body.some(b => b[0] === x && b[1] === y), feed = () => { do food = [Math.random() * W | 0, Math.random() * H | 0]; while (on(...food)); };
    const cell = ([x, y], c) => { g.fillStyle = c; g.fillRect(x * 12 + 1, y * 12 + 45, 10, 10); }; this.copy(AT.snake); feed();
    if (!robot) this.say('Snake', phone.matches ? 'Tap the top, bottom, left or right of the screen to turn.' : 'Turn with the arrow keys, or tap the edges of the screen.');
    const turn = d => { if (dead) return this.snake(); if ((d ^ 1) !== dir) want = d; }; let want = 3; this.turn = turn;
    const over = () => { dead = true; this.best = Math.max(this.best || 0, score); write(g, 'GAME OVER', 120, 137, 4, COL.warn, .5); write(g, `Score: ${score}  Best: ${this.best}`, 120, 182, 2, COL.content, .5); write(g, 'tap to retry', 120, 216, 1, COL.dim, .5); this.say('Game over', `Score ${score}. Tap to play again.`, true); };
    this.clock = setInterval(() => {
      if (dead || !this.seen || (!moving && robot)) return;
      if (robot) { const h = body[0], free = [0, 1, 2, 3].filter(d => (d ^ 1) !== dir).map(d => [d, h[0] + D[d][0], h[1] + D[d][1]]).filter(([, x, y]) => x >= 0 && y >= 0 && x < W && y < H && !on(x, y)).sort((a, b) => Math.abs(a[1] - food[0]) + Math.abs(a[2] - food[1]) - Math.abs(b[1] - food[0]) - Math.abs(b[2] - food[1])); if (free[0]) want = free[0][0]; }
      dir = want; const h = [body[0][0] + D[dir][0], body[0][1] + D[dir][1]];
      if (h[0] < 0 || h[1] < 0 || h[0] >= W || h[1] >= H || on(...h)) return over();
      const ate = h[0] === food[0] && h[1] === food[1]; if (ate) { score++; feed(); } else cell(body.pop(), '#000'); body.unshift(h);
      cell(food, COL.warn); body.forEach((b, i) => cell(b, i ? COL.content : COL.accent));
      g.fillStyle = '#000'; g.fillRect(0, 262, 240, 28); write(g, `Score: ${score}`, 6, 270, 2, COL.dim); write(g, `Len: ${body.length}`, 234, 270, 2, COL.dim, 1);
    }, 150);
    this.keys([['Up', 0, 0, 240, 100, () => turn(0)], ['Left', 0, 100, 120, 120, () => turn(2)], ['Right', 120, 100, 120, 120, () => turn(3)], ['Down', 0, 220, 240, 72, () => turn(1)], ['Back', 0, 292, 240, 28, () => this.games()]]);
  }

  run(name, robot) {                                                    // starts a tool without going through the menu
    if (name === 'Safety Check') this.listen(); else if (name === 'Games') { this.snake(robot); if (robot) this.say('Snake', 'Playing by itself. Tap the screen to take over.'); } else { const [id, p, k] = where[name]; this.show(MENU[id].t[p * 8 + k][0].slice(5)); }
  }
  async demo() {                                                        // shows one tool after the other until somebody touches it
    const me = this.script = {}, wait = (ms, step) => new Promise((ok, no) => { let gone = 0; const t = setInterval(() => { if (this.script !== me) { clearInterval(t); step?.(0); no(); } else if (this.seen && moving) { gone += 100; step?.(gone / ms); if (gone >= ms) { clearInterval(t); step?.(0); ok(); } } }, 100); });
    try { for (;;) {
      await wait(1500); for (const [name, ms] of [['Safety Check', 8200], ['Hidden Cam Finder', 9600], ['Tracker Watch', 8000], ['Evil Twin Watch', 6000], ['WiFi Body', 7000], ['WiFi Radar', 5800], ['New Device Alert', 6000], ['Games', 8000]]) { this.run(name, true); await wait(ms, p => this.progress?.(name, p)); }
      this.menu('main'); this.say('Tap the screen', 'It works like the real one. Or choose a tool.');
    } } catch {}
  }
}
let last = null;
document.addEventListener('keydown', e => { const d = { ArrowUp: 0, ArrowDown: 1, ArrowLeft: 2, ArrowRight: 3 }[e.key]; if (d === undefined || !last || last.mode !== 'snake' || !last.seen || e.target.matches?.('input,textarea')) return; e.preventDefault(); last.hand(); last.turn(d); });

// the first screen
const read = $('#read'), tag = $('#tag'), tiles = $$('#menu button'), one = new Shark($('#one'), (a, b) => { read.setAttribute('aria-live', one.script ? 'off' : 'polite'); $('b', read).textContent = a; $('span', read).textContent = b; });
one.used = false; one.ready = () => { if (!one.used && moving) one.demo(); };
one.mark = (mode, tool) => { tiles.forEach(b => { const on = b.dataset.run === tool; if (on === b.classList.contains('on')) return; b.className = on ? 'on' : ''; }); tag.textContent = mode === 'film' ? (tool.startsWith('3D') || tool === 'WiFi Body' || tool === 'Breathing' ? 'Drawn from a simulated signal.' : 'An example with made-up names.') : mode === 'check' ? 'An example. It runs faster here.' : ''; };
one.progress = (name, p) => tiles.find(b => b.dataset.run === name).style.setProperty('--p', p);
const show = () => { const g = $('.desk .glass'), r = g.getBoundingClientRect(); if (r.top < 40 || r.bottom > innerHeight + 40) g.scrollIntoView({ block: 'start' }); };      // on a phone the screen comes back into view
tiles.forEach(b => b.onclick = () => { one.hand(); one.run(b.dataset.run); show(); });
$('#menu').onkeydown = e => { const across = getComputedStyle($('#menu')).gridTemplateColumns.split(' ').length, d = { ArrowLeft: -1, ArrowRight: 1, ArrowUp: -across, ArrowDown: across }[e.key], n = tiles[tiles.indexOf(document.activeElement) + d]; if (n && one.mode !== 'snake') { e.preventDefault(); n.focus(); } };
$('#power').onclick = () => { one.hand(); one.start(); show(); };
sheet.ready.then(() => { if (calm) one.menu('main'); else one.start(); });
$$('.pause').forEach(b => { if (calm) b.textContent = 'Play'; b.onclick = () => { moving = !moving; b.textContent = moving ? 'Pause' : 'Play'; one.roll(); two.roll(); three.roll(); if (moving && one.mode === 'menu' && !one.script) one.demo(); }; });

// icons cut out of the device's own menu
const face = (i, [id, p, k]) => { i.style.setProperty('--x', k); i.style.setProperty('--y', MENU[id].p / 2 + p); };      // the place in img/icons.png (see icons.py)
$$('[data-icon]').forEach(i => { i.setAttribute('aria-hidden', 'true'); face(i, where[i.dataset.icon]); });

// the links on top: which part you are in, and the menu on small screens
const nav = $('#nav'), links = $$('a', nav), open_ = $('#open'), fold = on => { nav.classList.toggle('on', on); open_.setAttribute('aria-expanded', String(on)); open_.textContent = on ? 'Close' : 'Menu'; };
open_.onclick = () => fold(!nav.classList.contains('on')); nav.onclick = e => { if (e.target.closest('a')) fold(false); };
document.addEventListener('keydown', e => { if (e.key === 'Escape' && nav.classList.contains('on')) { fold(false); open_.focus(); } if (e.key === '/' && !e.target.matches?.('input,textarea') && !e.metaKey && !e.ctrlKey) { e.preventDefault(); $('#q').focus(); } });
document.addEventListener('pointerdown', e => { if (!e.target.closest('.bar') && nav.classList.contains('on')) fold(false); });
let tick = 0; const here = () => { tick = 0; let at = null; for (const a of links) if ($(a.hash).getBoundingClientRect().top < innerHeight * .5) at = a; for (const a of links) a === at ? a.setAttribute('aria-current', 'true') : a.removeAttribute('aria-current'); };
addEventListener('scroll', () => { tick ||= requestAnimationFrame(here); }, { passive: true }); here();

// the parts: the photo moves to the one you choose
const view = $('#view'), shots = $$('.shot', view), mark = $('#mark'), keys_ = $$('#parts button'); let part = 0;
const aim = i => { part = i; const [of, x, y, wide] = PARTS[i], W = view.clientWidth, H = view.clientHeight; if (!W) return;
  for (const m of shots) { const w = +m.dataset.w, h = +m.dataset.h, on = m.dataset.of === of, fit = Math.min(W / w, H / (of === 'front' && m === shots[0] ? 1120 : h)), k = on && wide ? Math.max(W / wide, m === shots[0] ? 0 : H / h, .8) : fit;
    const room = (all, size, at) => all >= size ? Math.max(Math.min(size / 2 - at, 0), size - all) : (size - all) / 2, l = room(w * k, W, x * w * k), t = !wide && m === shots[0] ? 0 : room(h * k, H, y * h * k);
    m.style.width = w + 'px'; m.style.height = h + 'px'; m.style.transform = `translate(${l}px,${t}px) scale(${k})`; m.classList.toggle('on', on); if (on) { mark.style.transform = `translate(${l + x * w * k}px,${t + y * h * k}px)`; mark.style.opacity = wide ? 1 : 0; } }
  keys_.forEach((b, n) => b.setAttribute('aria-pressed', String(n === i))); };
keys_.forEach((b, i) => { b.onclick = () => aim(i); }); new ResizeObserver(() => aim(part)).observe(view);
// the photo of the front starts up again and again
const three = new Shark($('#three')); three.pad.remove(); three.ready = () => { three.soon = setTimeout(() => moving && three.start(), 6000); }; three.keys = () => {};
new IntersectionObserver((e, eye) => { if (e.at(-1).isIntersecting) { eye.disconnect(); sheet.ready.then(() => { three.menu('main'); if (moving) three.start(); }); } }, { threshold: .3 }).observe(view);

// all tools, with a second screen that shows where each one is
const two = new Shark($('#two')), side = $('.side'), path = $('#path'); let picked = null; sheet.ready.then(() => two.menu('main'));
const way = ([id], n) => { const p = [n]; while (id !== 'main') { p.unshift(MENU[id].n); id = MENU[id].up; } return p.join(' > '); };
const top_ = id => { while (MENU[id].up && MENU[id].up !== 'main') id = MENU[id].up; return id; };
const tools = Object.entries(MENU).flatMap(([id, m]) => m.t.map((t, i) => [...t, [id, i >> 3, i & 7]]).filter(t => t[0] !== 'back' && !MENU[t[0]]).map(t => ({ w: t[3], n: t[1], x: !!t[0] || RUNS.includes(t[1]), d: t[2], g: top_(id), s: (t[1] + ' ' + t[2] + ' ' + m.n + ' ' + MENU[top_(id)].n).toLowerCase().replace(/[‑-]/g, '') })));
const q = $('#q'), chips = $('#chips'), list = $('#list'), more = $('#more'); let group = '', all = false, first = null;
for (const [id, name] of [['', 'All'], ['runs', 'Runs here'], ...MENU.main.t.map(t => [t[0], t[1]])]) { const b = document.createElement('button'); b.type = 'button'; b.textContent = name; b.setAttribute('aria-pressed', String(id === '')); b.onclick = () => { group = id; all = false; picked = null; $$('button', chips).forEach(o => o.setAttribute('aria-pressed', String(o === b))); two.menu(MENU[id] ? id : 'main'); path.textContent = ''; draw(); }; chips.append(b); }
function draw() {
  const words = q.value.toLowerCase().replace(/[‑-]/g, '').split(/\s+/).filter(Boolean), hits = tools.filter(t => (!group || (group === 'runs' ? t.x : t.g === group)) && words.every(w => t.s.includes(w)));
  if (words.length) hits.sort((a, b) => b.n.toLowerCase().includes(words[0]) - a.n.toLowerCase().includes(words[0]));
  first = hits[0]; const few = all || hits.length <= 14 ? hits : hits.slice(0, 12);
  list.replaceChildren(...few.map(t => { const li = document.createElement('li'), b = document.createElement('button'), i = document.createElement('i'), s = document.createElement('span'), h = document.createElement('b'), d = document.createElement('span'); b.type = 'button'; i.className = 'px'; h.textContent = t.n; d.textContent = t.d; s.append(h, d); const at = document.createElement('em'); at.className = 'at'; at.textContent = way(t.w, t.n); if (t.x) { const e = document.createElement('em'); e.textContent = 'Runs here'; s.append(e); } s.append(at); b.append(i, s); li.append(b); face(i, t.w);
    const on = () => { if (picked === t && b.className) return; picked = t; $$('.on', list).forEach(o => o.className = ''); b.className = 'on'; two.menu(...t.w); path.textContent = way(t.w, t.n); }; b.onclick = () => { picked = null; on(); if (!t.x) return; const s = side.offsetParent ? two : one; if (s === one) { one.hand(); one.menu(...t.w); $('.desk .glass').scrollIntoView({ block: 'start' }); } clearTimeout(s.soon); s.touch(tile(t.w[2])[0] + 57, tile(t.w[2])[1] + 25); s.soon = setTimeout(() => s.open(t.w[2], true), s === one ? 900 : 450); }; b.onfocus = on; b.onpointerenter = e => e.pointerType === 'mouse' && on(); return li; }));
  $('#none').hidden = hits.length > 0; $('#count').textContent = `${hits.length} tools`; more.hidden = few.length === hits.length; more.textContent = `Show all ${hits.length} tools`;
}
let typing; q.oninput = () => { all = false; if (q.value && group) { group = ''; $$('button', chips).forEach((o, i) => o.setAttribute('aria-pressed', String(!i))); } draw(); clearTimeout(typing); typing = setTimeout(() => { if (q.value && first) { two.menu(...first.w); path.textContent = way(first.w, first.n); } }, 200); };
more.onclick = () => { const n = list.children.length; all = true; draw(); list.children[n]?.firstChild.focus({ preventScroll: true }); };
draw();
