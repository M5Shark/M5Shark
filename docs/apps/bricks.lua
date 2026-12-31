-- name: Bricks
-- version: 1
-- api: 1
-- by: M5Shark
-- about: Move the bat with a finger
-- icon: 000000fdfdfcfdfdfcfdfdfc000000ffbefcffbefcffbefc000000fde000fde000fde00000030000078000078000030000000000000000000007ff0007ff0007ff00
-- kind: game
-- more: Move your finger to move the bat and keep the ball in the air. Bright bricks need two hits. Now and then something falls out: catch it for a wider bat or one more ball. Six walls, then they come back faster.
local WALLS = {
  {"11111111", "11111111", "11111111", "11111111"},
  {"2.1..1.2", ".112211.", "11222211", ".112211.", "2.1..1.2"},
  {"21212121", "........", "12121212", "........", "21212121"},
  {"...22...", "..1111..", ".111111.", "11211211", "11111111", ".1.11.1."},
  {"2......2", "12....21", "112..211", "11122111", "112..211", "12....21"},
  {"22222222", "2.1111.2", "2.1221.2", "2.1111.2", "22222222"},
}
local BW, BH, TOP = 29, 13, 30
local best = load("best", 0)
local wall, balls, lives, score, level, bat, wide, gifts, sparks, state, t, new, left
local function build()
  wall, left = {}, 0
  for r, line in ipairs(WALLS[(level - 1) % #WALLS + 1]) do
    wall[r] = {}
    for c = 1, 8 do local v = tonumber(line:sub(c, c)); wall[r][c] = v; if v then left = left + 1 end end
  end
end
local function serve() balls = {{x = bat, y = 226, dx = 0, dy = 0, held = true}}; gifts = {}; wide = 0 end
local function start() lives, score, level, bat, sparks, new = 3, 0, 1, 120, {}, false; build(); serve(); state = "play" end
start(); state = "ready"
local function size() return wide > 0 and 66 or 44 end

local function hit(b)                                  -- a brick at this place?
  local c, r = (b.x - 4) // BW + 1, (b.y - TOP) // BH + 1
  c, r = math.tointeger(c), math.tointeger(r)
  if not (wall[r] and c >= 1 and c <= 8 and wall[r][c]) then return false end
  wall[r][c] = wall[r][c] > 1 and wall[r][c] - 1 or nil
  local x, y = 4 + (c - 0.5) * BW, TOP + (r - 0.5) * BH
  score = score + 1
  if not wall[r][c] then
    left = left - 1
    for _ = 1, 5 do sparks[#sparks + 1] = {x = x + rnd(-10, 10), y = y, dx = rnd(-50, 50), dy = rnd(-60, 20), t = 0.5} end
    if rnd(9) == 1 then gifts[#gifts + 1] = {x = x, y = y, ball = rnd(2) == 1} end
  end
  return true
end
local function fly(b, dt)
  local n = 1 + (math.max(math.abs(b.dx), math.abs(b.dy)) * dt) // 4
  for _ = 1, n do
    b.x = b.x + b.dx * dt / n
    if b.x < 4 then b.x, b.dx = 4, math.abs(b.dx) elseif b.x > 235 then b.x, b.dx = 235, -math.abs(b.dx) elseif hit(b) then b.dx = -b.dx; b.x = b.x + b.dx * dt / n end
    b.y = b.y + b.dy * dt / n
    if b.y < 27 then b.y, b.dy = 27, math.abs(b.dy) elseif hit(b) then b.dy = -b.dy; b.y = b.y + b.dy * dt / n end
    if b.dy > 0 and b.y > 228 and b.y < 238 and math.abs(b.x - bat) < size() / 2 + 3 then
      local v = math.min(150 + level * 12 + score / 6, 260)
      local a = math.max(-1.05, math.min(1.05, (b.x - bat) / (size() / 2) * 1.05))
      b.dx, b.dy, b.y = math.sin(a) * v, -math.cos(a) * v, 228
    end
  end
  return b.y < 256
end

function update(dt)
  t = (t or 0) + dt; cls()
  local fx = finger()
  local touch = tapped()
  if fx and state == "play" then bat = math.max(size() / 2, math.min(240 - size() / 2, fx)) end
  wide = math.max(0, wide - dt)
  rect(0, 24, W, 1, EDGE); text(score, 6, 4, WHITE, 2); text("Wall " .. level, 120, 4, SOFT, 2, "middle")
  for i = 1, lives do disc(236 - i * 12, 11, 4, MAIN) end
  for r, row in pairs(wall) do for c = 1, 8 do local v = row[c]; if v then
    local x, y = 4 + (c - 1) * BW, TOP + (r - 1) * BH
    rect(x + 1, y + 1, BW - 2, BH - 2, v == 2 and MAIN or r % 2 == 0 and EDGE or DIM); rect(x + 1, y + 1, BW - 2, 1, v == 2 and WHITE or MAIN)
  end end end
  for i = #sparks, 1, -1 do local s = sparks[i]; s.t = s.t - dt; s.dy = s.dy + 260 * dt; s.x, s.y = s.x + s.dx * dt, s.y + s.dy * dt; rect(s.x, s.y, 2, 2, SOFT); if s.t < 0 then table.remove(sparks, i) end end
  if state == "play" then
    for i = #balls, 1, -1 do
      local b = balls[i]
      if b.held then b.x, b.y = bat, 226; if touch then b.held = false; b.dx, b.dy = rnd(-60, 60), -(150 + level * 12) end
      elseif not fly(b, dt) then table.remove(balls, i) end
    end
    for i = #gifts, 1, -1 do
      local g = gifts[i]; g.y = g.y + 70 * dt
      if g.y > 224 and g.y < 244 and math.abs(g.x - bat) < size() / 2 + 8 then
        if g.ball then balls[#balls + 1] = {x = bat, y = 220, dx = rnd(-80, 80), dy = -170} else wide = 14 end
        table.remove(gifts, i)
      elseif g.y > 256 then table.remove(gifts, i) end
    end
    if left == 0 then level = level + 1; build(); serve() end
    if #balls == 0 then
      lives = lives - 1
      if lives > 0 then serve() else state, t = "over", 0; if score > best then best, new = score, true; save("best", best) end end
    end
  end
  for _, g in ipairs(gifts) do box(g.x - 9, g.y - 5, 18, 11, WHITE); if g.ball then disc(g.x, g.y, 2, WHITE) else line(g.x - 5, g.y, g.x + 5, g.y, WHITE) end end
  local w = size(); rect(bat - w / 2, 232, w, 6, MAIN); rect(bat - w / 2, 232, w, 2, WHITE)
  for _, b in ipairs(balls) do disc(b.x, b.y, 3, WHITE) end
  if state == "ready" then
    rect(24, 116, 192, 86, BLACK); box(24, 116, 192, 86, MAIN)
    text("BRICKS", 120, 124, MAIN, 4, "middle"); text("Tap to start", 120, 160, WHITE, 2, "middle")
    text(best > 0 and "Best " .. best or "Your finger moves the bat", 120, 180, SOFT, 2, "middle")
    if touch then start() end
  elseif state == "over" then
    rect(24, 106, 192, 96, BLACK); box(24, 106, 192, 96, MAIN)
    text(score, 120, 114, WHITE, 5, "middle"); text(new and "New best!" or "Best " .. best, 120, 158, new and MAIN or SOFT, 2, "middle")
    text("Tap to play again", 120, 180, SOFT, 2, "middle")
    if t > 0.7 and touch then start() end
  elseif balls[1] and balls[1].held then text("Tap to serve", 120, 200, SOFT, 2, "middle") end
end
