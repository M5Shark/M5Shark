-- name: Merge
-- version: 1
-- api: 1
-- by: M5Shark
-- about: Swipe equal numbers together
-- icon: 7f0000ff8000c18000dd8000dd8ffcdd9ffcc19ffcff9ffc7f1e3c001e1c08ffdc08ff3c001efc7f1e1cff9ffcc19ffcdd9ffcdd8ffcdd8000c18000ff80007f0000
-- kind: game
-- more: Swipe up, down, left or right. Two equal numbers that meet become one of twice the size. How far do you get before the board is full? Your game is kept when you leave.
local S, G, X, Y = 47, 4, 14, 40
local best, score, cells, pop, over = load("best", 0), 0, {}, {}, false
local LOOK = {[2] = {DARK, SOFT}, [4] = {EDGE, WHITE}, [8] = {DIM, WHITE}, [16] = {SOFT, BLACK}, [32] = {MAIN, BLACK}, [64] = {WHITE, BLACK}}

local function add()
  local free = {}
  for i = 1, 16 do if cells[i] == 0 then free[#free + 1] = i end end
  if #free == 0 then return end
  local i = free[rnd(#free)]
  cells[i] = rnd(10) == 1 and 4 or 2; pop[i] = 0.15
end
local function keep() local t = {}; for i = 1, 16 do t[i] = cells[i] end; save("board", over and nil or table.concat(t, " ")); save("score", score) end
local function start() for i = 1, 16 do cells[i] = 0 end; score, over, pop = 0, false, {}; add(); add(); keep() end
local function stuck()
  for i = 1, 16 do
    if cells[i] == 0 or (i % 4 ~= 0 and cells[i] == cells[i + 1]) or (i < 13 and cells[i] == cells[i + 4]) then return false end
  end
  return true
end
do                                                     -- the game from last time
  local n = 0
  for v in load("board", ""):gmatch("%d+") do n = n + 1; cells[n] = math.tointeger(tonumber(v)) or 0 end
  if n == 16 then score = load("score", 0) else start() end
end

local WAYS = {left = {1, 4, 1}, right = {4, 4, -1}, up = {1, 1, 4}, down = {13, 1, -4}}
local function move(way)
  local first, across, step = table.unpack(WAYS[way])
  local moved = false
  for row = 0, 3 do
    local at, put, last = first + row * across, 0, 0
    for k = 0, 3 do
      local i = at + k * step
      local v = cells[i]
      if v ~= 0 then
        cells[i] = 0
        if v == last then local j = at + (put - 1) * step; cells[j] = v * 2; pop[j] = 0.15; score = score + v * 2; last = 0; moved = true
        else local j = at + put * step; cells[j] = v; last = v; put = put + 1; if j ~= i then moved = true end end
      end
    end
  end
  if not moved then return end
  add()
  if score > best then best = score; save("best", best) end
  over = stuck(); keep()
end

function update(dt)
  cls()
  text("Score", 14, 1, SOFT, 1); text(score, 14, 11, WHITE, 3)
  text("Best", 166, 1, SOFT, 1, "right"); text(best, 166, 13, SOFT, 2, "right")
  if button("NEW", 176, 4, 50, 28) then start() end
  local way = swipe()
  if way and not over then move(way) end
  for i = 1, 16 do
    local x, y, v = X + (i - 1) % 4 * (S + G) + G, Y + (i - 1) // 4 * (S + G) + G, cells[i]
    if v == 0 then box(x, y, S, S, DARK)
    else
      local grow = pop[i] and 3 or 0
      local look = LOOK[v] or {BLACK, WHITE}
      rect(x - grow, y - grow, S + grow * 2, S + grow * 2, look[1]); box(x - grow, y - grow, S + grow * 2, S + grow * 2, v > 64 and WHITE or MAIN)
      if v > 64 then box(x + 2, y + 2, S - 4, S - 4, MAIN) end
      local size = v < 100 and 3 or v < 10000 and 2 or 1
      text(v, x + S // 2 + 1, y + S // 2 - (size == 3 and 11 or size == 2 and 8 or 4), look[2], size, "middle")
    end
    if pop[i] then pop[i] = pop[i] - dt; if pop[i] <= 0 then pop[i] = nil end end
  end
  if over then
    rect(30, 104, 180, 72, BLACK); box(30, 104, 180, 72, MAIN)
    text("The board is full", 120, 114, WHITE, 2, "middle"); text(score, 120, 134, MAIN, 3, "middle"); text("NEW starts again", 120, 158, SOFT, 1, "middle")
  end
end
