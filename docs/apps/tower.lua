-- name: Tower
-- version: 1
-- api: 1
-- by: M5Shark
-- about: Drop each floor in place
-- icon: 00000007ffe007ffe007ffe00000000000003fffc03999c03999c03fffc00000001fffe01ccce01ccce01fffe00000003fffe03999e03999e03fffe0000000fffffc
-- kind: game
-- more: Each floor slides from side to side. Tap to drop it. What hangs over is cut off, so the next floor gets smaller. Hit it exactly and the floor grows back a little.
local best = load("best", 0)
local HIGH = 14
local floors, cur, piece, state, camera, combo, flash, t, stars, new = {}, nil, nil, "ready", 0, 0, 0, 0, {}, false
for i = 1, 24 do stars[i] = {rnd(0, 239), rnd(0, 251), rnd(3)} end

local function slab(x, y, w, c, light)
  rect(x, y, w, HIGH - 1, c); rect(x, y, w, 2, light); rect(x + w - 1, y, 1, HIGH - 1, light)
  for i = x + 8, x + w - 8, 14 do rect(i, y + 6, 5, 4, BLACK) end
end
local function nextFloor()
  local top, n = floors[#floors], #floors
  local left = n % 2 == 0
  cur = {x = left and -top.w or 240, w = top.w, v = (left and 1 or -1) * math.min(75 + n * 4, 210)}
end
local function start() floors = {{x = 55, w = 130}}; piece, combo, camera, flash, new = nil, 0, 0, 0, false; nextFloor(); state = "play" end
floors = {{x = 55, w = 130}, {x = 55, w = 130}, {x = 61, w = 124}, {x = 61, w = 118}, {x = 66, w = 113}}

local function drop()
  local top = floors[#floors]
  local d = cur.x - top.x
  if math.abs(d) >= top.w then                         -- missed it
    piece = {x = cur.x, w = cur.w, y = 0, v = 0, n = #floors + 1}
    state, t = "over", 0
    local s = #floors - 1
    if s > best then best, new = s, true; save("best", best) end
    return
  end
  if math.abs(d) < 4 then
    combo = combo + 1; flash = 0.25
    local w = math.min(130, top.w + (combo > 1 and 4 or 0))
    floors[#floors + 1] = {x = top.x - (w - top.w) // 2, w = w}
  else
    combo = 0
    local w = top.w - math.abs(d) // 1
    floors[#floors + 1] = {x = d > 0 and cur.x or top.x, w = w}
    piece = {x = d > 0 and top.x + top.w or cur.x, w = math.abs(d), y = 0, v = 0, n = #floors}
  end
  nextFloor()
end

function update(dt)
  t = t + dt
  local want = math.max(0, #floors - 9) * HIGH
  camera = camera + (want - camera) * math.min(1, dt * 7)
  cls()
  for _, s in ipairs(stars) do dot(s[1], (s[2] + camera / (s[3] + 1)) % H, s[3] == 1 and DIM or EDGE) end
  rect(0, 234 + camera, W, 40, DARK); rect(0, 234 + camera, W, 1, DIM)
  for i, f in ipairs(floors) do
    local y = 234 - i * HIGH + camera
    if y < H and y > -HIGH then
      local hot = i == #floors and flash > 0
      slab(f.x, y, f.w, hot and WHITE or i % 3 == 0 and DIM or i % 3 == 1 and EDGE or DARK, hot and WHITE or MAIN)
    end
  end
  flash = math.max(0, flash - dt)
  if piece then
    piece.v = piece.v + 500 * dt; piece.y = piece.y + piece.v * dt
    slab(piece.x, 234 - piece.n * HIGH + camera + piece.y, piece.w, DARK, DIM)
    if piece.y > 300 then piece = nil end
  end
  if state == "play" then
    cur.x = cur.x + cur.v * dt
    if cur.x > 240 - 10 then cur.v = -math.abs(cur.v) elseif cur.x < 10 - cur.w then cur.v = math.abs(cur.v) end
    slab(cur.x, 234 - (#floors + 1) * HIGH + camera, cur.w, SOFT, WHITE)
    text(#floors - 1, 120, 8, WHITE, 4, "middle")
    if combo > 1 then text("Exact x" .. combo, 120, 44, MAIN, 2, "middle") end
    if tapped() then drop() end
  elseif state == "ready" then
    text("TOWER", 120, 30, MAIN, 5, "middle")
    text("Tap to drop each floor", 120, 84, WHITE, 2, "middle"); text("exactly on the one below", 120, 102, SOFT, 2, "middle")
    if best > 0 then text("Best " .. best, 120, 130, SOFT, 2, "middle") end
    if tapped() then start() end
  else
    rect(40, 30, 160, 112, BLACK); box(40, 30, 160, 112, MAIN)
    text(#floors - 1, 120, 42, WHITE, 5, "middle")
    text(new and "New best!" or "Best " .. best, 120, 90, new and MAIN or SOFT, 2, "middle")
    text("Tap to build again", 120, 116, SOFT, 2, "middle")
    if t > 0.7 and tapped() then start() end
  end
end
