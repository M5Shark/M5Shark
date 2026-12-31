-- name: Reef Run
-- version: 1
-- api: 1
-- by: M5Shark
-- about: Hold to swim up, eat fish
-- icon: 000000000e00000e00001e00001e00403e00407f0041ff8047ff607ffff07ffff077ffe071ffc0607800407000006000000400100400100e003c0e383c0e383c0e38
-- kind: game
-- more: Hold a finger on the screen and the shark swims up, let go and it sinks. Slip through the gaps in the reef and eat the fish. It gets faster.
local SHARK = {
"..............###............./###...........###............./.##..........####............./..##.........#####............/..###.......###########......./...##...##################..../...#################.#.##.##../...#################.#.#######/...#################.#.##..#../..###..################......./..##...##.....#######........./.##.............###.........../.#.............###............/..............###.............",
"..............###............./..............###............./..##.........####............./..###........#####............/...##.......###########......./...###..##################..../...#################.#.##.##../...#################.#.#######/...#################.#.##..#../...##..################......./..##...##.....#######........./..##............###.........../..#............###............/..............###............."}
local FISH = "...###..#/.#######./########./.#######./...###..#"
local best = load("best", 0)
local state, y, vy, score, t, reefs, fish, bubbles, far, away, new
bubbles = {}
for i = 1, 16 do bubbles[i] = {x = rnd(0, 239), y = rnd(0, 230), s = rnd(1, 3)} end

local function start()
  y, vy, score, t, reefs, fish, far, new = 110, 0, 0, 0, {}, {}, 60, false
end
start(); state = "ready"

local function coral(x, y, up, seed, size)              -- a branch: a stem with knobs, always the same for one seed
  local d = up and -1 or 1
  for k = 0, size do
    local w = 9 - k * 6 // size
    rect(x - w // 2 + (seed * k // 3) % 3 - 1, y + d * k * 3 - (up and 3 or 0), w, 3, k > size - 2 and MAIN or k % 2 == 0 and DIM or EDGE)
  end
end
local function reef(r)
  local function rock(y0, y1, lip, up)
    if y1 <= y0 then return end
    for y = y0 - y0 % 9, y1, 9 do
      local cut = (r.seed * (y // 9 + 5) // 3) % 5
      local a, b = math.max(y, y0), math.min(y + 9, y1)
      rect(r.x + cut, a, 34 - cut - (cut * 3 % 4), b - a, (y // 9 + r.seed) % 3 == 0 and EDGE or DARK)
      if b - a > 5 then rect(r.x + 8 + cut * 3, a + 3, 5, 2, DIM) end
    end
    rect(r.x + 1, up and lip or lip - 4, 32, 4, DIM); rect(r.x + 3, up and lip or lip - 1, 28, 1, MAIN)
  end
  rock(0, r.top - 14, r.top - 14, false); rock(r.bottom + 14, H, r.bottom + 14, true)
  for k = 0, 2 do
    local n = (r.seed + k * 2) % 3 + 2
    coral(r.x + 7 + k * 10, r.top - 15, false, r.seed + k, k == 1 and 4 or n); coral(r.x + 7 + k * 10, r.bottom + 15, true, r.seed + k + 1, k == 1 and 4 or n)
  end
end

local function sea(speed, dt)
  cls()
  for _, b in ipairs(bubbles) do
    b.x = b.x - speed * dt * b.s / 5; b.y = b.y - dt * 6 * b.s
    if b.x < -4 then b.x = 243 end
    if b.y < -4 then b.y = 236 end
    circle(b.x, b.y, b.s, DARK)
  end
  far = far + speed * dt
  rect(0, 240, W, 12, DARK)
  for i = 0, 12 do local x = (i * 20 - far) % 260 - 10; rect(x, 240, 11, 2, DIM); rect(x + 6, 246, 3, 2, EDGE) end
end

function update(dt)
  t = t + dt
  local speed = state == "play" and math.min(80 + score * 1.6, 165) or state == "ready" and 40 or 0
  sea(speed, dt)
  if state == "play" then
    vy = vy + (finger() and -430 or 330) * dt
    vy = math.max(-150, math.min(150, vy))
    y = y + vy * dt
    if y < 2 then y, vy = 2, 0 elseif y > 212 then y, vy = 212, 0 end
    if #reefs == 0 or reefs[#reefs].x < 96 then
      local gap, x = math.max(72, 108 - score), 246
      local mid = rnd(50, 190)
      if #reefs > 0 then local m = reefs[#reefs].mid; mid = math.max(m - 85, math.min(m + 85, mid)) end
      reefs[#reefs + 1] = {x = x, mid = mid, top = mid - gap // 2, bottom = mid + gap // 2, seed = rnd(1, 90)}
      if rnd(3) > 1 then fish[#fish + 1] = {x = x + 84, y = math.max(12, math.min(218, mid + rnd(-50, 50)))} end
    end
  end
  for i = #reefs, 1, -1 do
    local r = reefs[i]; r.x = r.x - speed * dt; reef(r)
    if state == "play" then
      if not r.past and r.x < 0 then r.past = true; score = score + 1 end
      if r.x < 84 and r.x + 34 > 38 and (y + 6 < r.top or y + 20 > r.bottom) then
        state, t = "over", 0
        if score > best then best, new = score, true; save("best", best) end
      end
    end
    if r.x < -40 then table.remove(reefs, i) end
  end
  for i = #fish, 1, -1 do
    local f = fish[i]; f.x = f.x - speed * 1.15 * dt
    art(FISH, f.x, f.y + math.sin(t * 5 + i) * 3, WHITE, 2)
    if state == "play" and f.x < 90 and f.x > 26 and math.abs(f.y + 5 - y - 14) < 19 then table.remove(fish, i); score = score + 2
    elseif f.x < -20 then table.remove(fish, i) end
  end
  local tail = SHARK[state == "over" and 1 or (now() // (finger() and 90 or 200)) % 2 + 1]
  if state == "ready" then y = 104 + math.sin(t * 2) * 6 end
  art(tail, 30, y, state == "over" and DIM or MAIN, 2)
  if state == "play" then text(score, 120, 8, WHITE, 4, "middle")
  elseif state == "ready" then
    text("REEF RUN", 120, 34, MAIN, 4, "middle")
    text("Hold to swim up", 120, 150, WHITE, 2, "middle"); text("Let go to sink", 120, 168, SOFT, 2, "middle")
    if best > 0 then text("Best " .. best, 120, 206, SOFT, 2, "middle") end
    if tapped() then start(); state = "play" end
  else
    rect(40, 66, 160, 112, BLACK); box(40, 66, 160, 112, MAIN)
    text(score, 120, 78, WHITE, 5, "middle")
    text(new and "New best!" or "Best " .. best, 120, 126, new and MAIN or SOFT, 2, "middle")
    text("Tap to swim again", 120, 152, SOFT, 2, "middle")
    if t > 0.7 and tapped() then start(); state = "play" end
  end
end
