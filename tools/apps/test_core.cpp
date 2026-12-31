// Tries to break out of the box the apps run in, and checks what belongs to it.
#include "fonts.h"
#include "../../m5shark/SharkAppsCore.h"
#include <chrono>
#include <string>
using namespace sharkapps;
static int bad = 0, all = 0;
#define CHECK(x) do { all++; if (!(x)) { bad++; printf("line %d: %s\n", __LINE__, #x); } } while (0)
static uint32_t skip = 0;
static uint32_t tick() { return skip + (uint32_t)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static uint32_t dice() { static uint32_t s = 99; s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
static uint8_t px[W * H];
static const char HEAD[] = "-- name: Test\n-- version: 3\n-- api: 1\n";
static std::string why; static Saved kept;
// Runs it for a few frames. true: no fault.
static bool run(const std::string& code, int frames = 2, bool gps = false, bool wifi = false) {
  App* a = new App; a->cv.px = px; a->clock = tick; a->dice = dice; a->saved = kept;
  const std::string all_ = std::string(HEAD) + (gps ? "-- uses: gps\n" : "") + (wifi ? "-- uses: wifi\n" : "") + code;
  CHECK(readInfo("test", all_.data(), all_.size(), a->info));
  bool ok = a->open(all_.data(), all_.size(), nullptr, 512 * 1024);
  for (int i = 0; i < frames && ok; i++) ok = a->frame(0.03f);
  why = a->error; kept = a->saved;
  a->close(); CHECK(a->used() == 0);
  delete a; return ok;
}
static bool says(const char* t) { if (why.find(t) != std::string::npos) return true; printf("  it said: %s\n", why.c_str()); return false; }

int main() {
  const std::string U = "function update(dt) end\n";
  // the first lines
  Info f; auto info = [&](const char* id, const std::string& t) { return readInfo(id, t.data(), t.size(), f); };
  CHECK(info("a-1", "-- name: Hi there\r\n-- version: 12\n-- api: 1\n-- uses: gps, wifi\n-- about: Yes\nx=1\n-- name: No\n"));
  CHECK(!strcmp(f.name, "Hi there") && f.version == 12 && f.gps && f.wifi && !strcmp(f.about, "Yes") && !f.icon);
  CHECK(!info("a", "x=1")); CHECK(!info("a", "-- name: x\n")); CHECK(!info("a", "")); CHECK(!info("a", "--")); CHECK(!info("a", "-- version: 1\n-- api: 1\n-- name:\n"));
  for (const char* i : {"", "A", "a b", "../a", "a/b", "a.b", "-a", "abcdefghijklmnopqrstuvwxyz"}) CHECK(!goodId(i));
  CHECK(info("a", "-- name: a\"b\\c\n-- version: 1\n-- api: 1\n") && !strcmp(f.name, "a'b'c"));
  CHECK(goodId("reef-run") && goodId("2048"));
  CHECK(info("a", std::string("-- name: x\n-- version: 1\n-- api: 1\n-- icon: ") + std::string(131, 'f') + "c\n") && f.icon && f.rows[0] == 0xffffff && f.rows[21] == 0xfffffc);
  CHECK(info("a", std::string("-- name: x\n-- version: 1\n-- api: 1\n-- icon: ") + std::string(132, 'z') + "\n") && !f.icon);
  CHECK(info("a", "-- name: " + std::string(900, 'n') + "\n-- version: 1\n-- api: 1") && strlen(f.name) == 24);

  // it works at all
  CHECK(run(U)); CHECK(run("n=0 function update(dt) n=n+dt cls() text(n,1,1) text('hi',120,9,WHITE,3,'middle') rect(-5,-5,900,900,DARK) line(-4000,-9,4000,900) disc(0,0,50) circle(1,1,9) box(0,0,W,H) art('#.#/###',4,4,MAIN,2) end", 5));
  CHECK(run("function update() text(1/0,1,1) text(0/0,2,2) rect(0/0,1/0,-1/0,5) disc(1e30,-1e30,1e9) circle(5,5,-3) art('',0,0) text('',0,0,MAIN,12,'right') text(('w'):rep(4000),-3000,20) end"));
  CHECK(!run("x=1") && says("no update")); CHECK(!run(U + "x = = 1") && says("test:5")); CHECK(!run("function update() local a a.b=1 end") && says("nil value"));
  CHECK(!run("function update() rect('a',1,1,1) end") && says("number expected")); CHECK(!run("function update() cls(99) end") && says("no such colour"));
  CHECK(run("function update() quit() end", 1) == false && why.empty()); CHECK(run("function update() pcall(quit) while true do end end", 1) == false && why.empty());

  CHECK(run("function update() cls() button('A',10,10,60,30) button('B',80,10,60,30,true) button('C',150,10,60,30,false) end")); CHECK(px[25 * W + 14] == DARK && px[25 * W + 84] == MAIN && px[25 * W + 154] == DARK);
  // no way out
  CHECK(run("for _,n in ipairs{'io','os','debug','package','require','loadfile','dofile','loadstring','collectgarbage','print','coroutine','gps','wifi'} do assert(_G[n]==nil, n) end assert(string.dump==nil and load('return 1')==nil and load('x')==nil) " + U));
  CHECK(run("assert(type(gps)=='function' and wifi==nil) local g=gps() assert(g.fix==false and g.metres==0) " + U, 2, true)); CHECK(run("local w,age=wifi() assert(#w==0 and age==nil) " + U, 2, false, true));
  CHECK(!run(std::string("\x1bLua", 4) + U)); { App a; a.cv.px = px; a.clock = tick; a.dice = dice; const char bin[] = "\x1bLuaU"; CHECK(!a.open(bin, 5, nullptr, 512 * 1024) && strstr(a.error, "binary")); a.close(); }

  // it can't hang or eat everything
  CHECK(!run("function update() local t={} while true do t[#t+1]=('x'):rep(1000)..#t end end") && says("memory"));
  CHECK(!run("function update() local s='x' while true do s=s..s end end") && says("memory"));
  CHECK(!run("local function f() return 1+f() end function update() f() end") && says("overflow"));
  CHECK(!run("function update() local s='a' s:gsub('a',function() return s:gsub('a',function() error('deep') end) end) end") && says("deep"));
  CHECK(!run("local function g() return (('a'):gsub('a',g)) end function update() g() end") && (says("overflow") || says("C stack")));
  CHECK(!run("x=" + std::string(3000, '(') + "1" + std::string(3000, ')') + " " + U) && (says("C stack") || says("levels") || says("limit")));
  CHECK(!run("x=" + std::string(3000, '{') + std::string(3000, '}') + " " + U) && says("C"));
  { const uint32_t t = tick(); CHECK(!run("function update() while true do end end") && says("stuck")); CHECK(tick() - t < 9000); }
  { App a; a.cv.px = px; a.clock = tick; a.dice = dice; const char c[] = "function update() while true do pcall(function() while true do end end) end end"; CHECK(a.open(c, strlen(c), nullptr, 1 << 19)); a.stop = true; const uint32_t t = tick(); CHECK(!a.frame(0) && !a.error[0]); CHECK(tick() - t < 300); a.close(); }   // Back

  // what it keeps
  kept = Saved();
  CHECK(run("assert(load('best')==nil and load('best',5)==5) save('best',120) save('name','a b\\tc\\nd') save('on',true) save('off',false) save('f',1.5) " + U)); CHECK(kept.changed);
  CHECK(run("assert(load('best')==120 and math.type(load('best'))=='integer') assert(load('name')=='a b c d') assert(load('on')==true and load('off')==false and load('f')==1.5) save('best',7) save('on') assert(load('on','x')=='x' and load('best')==7) " + U));
  CHECK(run("local n=0 while save('k'..n, ('v'):rep(200)) do n=n+1 end assert(n>10 and n<21) assert(load('k3')==('v'):rep(200) and load('best')==7) " + U)); CHECK(strlen(kept.t) < SAVE_MAX);
  CHECK(!run("save('a b',1) " + U) && says("short name")); CHECK(!run("save('x',{}) " + U));
  { Saved s; const char junk[] = "good\tn\t12\nbad line\n\tn\t1\nx\tq\t1\nlong-long-long-long-long-name\tn\t1\ntwo\ts\thi\nno end"; s.read(junk, sizeof(junk) - 1); CHECK(!strcmp(s.t, "good\tn\t12\ntwo\ts\thi\n")); s.set("good", 0, ""); CHECK(!strcmp(s.t, "two\ts\thi\n")); s.changed = false; s.set("two", 's', "hi"); CHECK(!s.changed); s.set("two", 's', "h"); CHECK(s.changed && !strcmp(s.t, "two\ts\th\n")); }

  // dice
  CHECK(run("local s={} for i=1,600 do local r=rnd(6) assert(r>=1 and r<=6) s[r]=(s[r] or 0)+1 end for i=1,6 do assert(s[i]>60) end assert(rnd(4,4)==4) assert(math.random()<1 and math.random(3)<4) rnd(-2147483648,2147483647) " + U)); CHECK(!run("rnd(5,1) " + U));

  // the finger
  { Finger g; g.now(true, 50, 50); CHECK(g.tap && g.down); g.seen(); g.now(true, 90, 55); CHECK(!g.tap && g.x == 90); g.now(false, 0, 0); CHECK(!g.down && g.swipe == 'r' && g.x == 90); g.seen(); CHECK(!g.swipe); g.now(true, 9, 99); g.now(false, 0, 0); CHECK(!g.swipe); g.now(true, 9, 99); g.now(true, 9, 20); g.now(false, 0, 0); CHECK(g.swipe == 'u'); }
  { Touches t; Finger g; t.sample(true, 10, 20, 100); t.sample(true, 11, 21, 110); t.sample(true, 60, 22, 120); CHECK(t.n == 2); t.next(g); CHECK(g.tap && g.x == 10 && g.y == 20); g.seen();
    t.next(g); CHECK(!g.tap && g.down && g.x == 60); t.next(g); CHECK(g.down); t.sample(false, 0, 0, 130); t.sample(true, 61, 22, 140); t.next(g); CHECK(g.down && g.x == 61);   // a flicker is no lift
    t.sample(false, 0, 0, 150); t.sample(false, 0, 0, 170); CHECK(!t.n); t.sample(false, 0, 0, 181); t.next(g); CHECK(!g.down && g.swipe == 'r'); g.seen();
    for (int i = 0; i < 9; i++) { t.sample(true, i, i, 1000 + i * 100); t.sample(false, 0, 0, 1010 + i * 100); t.sample(false, 0, 0, 1050 + i * 100); } CHECK(t.n == 8 && !t.q[7].down); for (int i = 0; i < 8; i++) t.next(g); CHECK(!g.down && !t.n); }
  { Walk w; CHECK(w.step(false, 1, 1, 0, 0) == 0 && !w.known); CHECK(w.step(true, 48858400, 2294500, 5, 1000) == 0 && w.known); float m = 0; for (int i = 1; i <= 100; i++) m += w.step(true, 48858400 + i * 20, 2294500, 8, 1000 + i * 1000); CHECK(m > 215 && m < 226);
    m = 0; for (int i = 0; i < 50; i++) m += w.step(true, 48860400 + (i % 3) * 30, 2294500, 0.4f, 200000 + i * 1000); CHECK(m == 0); CHECK(w.step(true, 49860400, 2294500, 30, 251000) == 0); }   // wandering, then a wrong fix
  // the list
  CHECK(listTap(100, 5, 12, 0) == 0 && listTap(100, 200, 12, 1) == 9 && listTap(100, 100, 12, 2) == -1 && listTap(10, 220, 12, 0) == -2 && listTap(230, 220, 12, 0) == -3 && listTap(120, 220, 12, 0) == -1 && listTap(10, 220, 4, 0) == -1);
  { Canvas c{px}; Info a[7]; for (auto& i : a) { strcpy(i.name, "WWWWWWWWWWWWWWWWWWWWWWWW"); strcpy(i.about, "Something it does that is longer than the row can hold"); } drawList(c, a, 7, 0); drawList(c, a, 7, 1); drawList(c, a, 0, 0); drawList(c, a, 0, 0, false); drawStopped(c, "Test", "test:12: attempt to index a nil value (field 'somethinglongwithoutspacesatallinit') and more of that until it is full, really"); }
  printf("%d checks, %d wrong\n", all, bad); return bad != 0;
}
