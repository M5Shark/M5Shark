-- name: Life
-- version: 1
-- api: 1
-- by: M5Shark
-- about: Cells that live and die
-- icon: 00000000f80000f80000f80000f80000f8000000000003e00003e00003e00003e00003e00000003efbe03efbe03efbe03efbe03efbe0000000000000000000000000
-- kind: fun
-- more: Conway's Game of Life. A cell lives on with two or three neighbours and is born where there are exactly three. Draw your own with a finger, press PLAY and watch what becomes of it.
local COLS, ROWS, S = 48, 40, 5
local grid, other, age, play, turn, wait, born = {}, {}, {}, false, 0, 0, nil
local function clear() for i = 1, COLS * ROWS do grid[i], other[i], age[i] = 0, 0, 0 end turn = 0 end
local function random() for i = 1, COLS * ROWS do grid[i] = rnd(4) == 1 and 1 or 0; age[i] = 0 end turn = 0 end
clear()
for _, c in ipairs {{2, 1}, {3, 2}, {1, 3}, {2, 3}, {3, 3}} do grid[(c[2] + 3) * COLS + c[1] + 5] = 1 end   -- a glider
for _, c in ipairs {{1, 5}, {1, 6}, {2, 5}, {2, 6}, {11, 5}, {11, 6}, {11, 7}, {12, 4}, {12, 8}, {13, 3}, {13, 9}, {14, 3}, {14, 9}, {15, 6}, {16, 4}, {16, 8}, {17, 5}, {17, 6}, {17, 7}, {18, 6}, {21, 3}, {21, 4}, {21, 5}, {22, 3}, {22, 4}, {22, 5}, {23, 2}, {23, 6}, {25, 1}, {25, 2}, {25, 6}, {25, 7}, {35, 3}, {35, 4}, {36, 3}, {36, 4}} do grid[(c[2] + 12) * COLS + c[1] + 5] = 1 end   -- and a gun that makes them
local function step()
  local g, new = grid, other
  for r = 0, ROWS - 1 do
    local up, here, down = (r - 1) % ROWS * COLS, r * COLS, (r + 1) % ROWS * COLS
    local a, b = g[up + COLS] + g[here + COLS] + g[down + COLS], g[up + 1] + g[here + 1] + g[down + 1]
    for c = 1, COLS do
      local d = c == COLS and 1 or c + 1
      local e = g[up + d] + g[here + d] + g[down + d]
      local me = g[here + c]
      local k = a + b + e - me
      if k == 3 or (k == 2 and me == 1) then new[here + c] = 1; age[here + c] = me == 1 and age[here + c] + 1 or 0 else new[here + c] = 0 end
      a, b = b, e
    end
  end
  grid, other = new, g; turn = turn + 1
end

function update(dt)
  local x, y = finger()
  if x and y < ROWS * S then
    local i = y // S * COLS + x // S + 1
    if tapped() then born = 1 - grid[i] end
    if born then grid[i], age[i] = born, 0 end
  else born = nil end
  wait = wait - dt
  if play and not born and wait <= 0 then step(); wait = 0.08 end
  cls()
  local alive = 0
  for r = 0, ROWS - 1 do
    local line = r * COLS
    for c = 1, COLS do if grid[line + c] == 1 then alive = alive + 1; rect((c - 1) * S, r * S, S - 1, S - 1, age[line + c] < 1 and WHITE or age[line + c] < 8 and MAIN or DIM) end end
  end
  rect(0, 200, W, 1, EDGE)
  if not play then text(turn == 0 and "Draw with a finger" or "Paused", 4, 205, SOFT, 1) end
  text(alive .. " alive, turn " .. turn, 236, 205, SOFT, 1, "right")
  if button(play and "PAUSE" or "PLAY", 4, 217, 74, 32, not play) then play = not play end
  if button("STEP", 82, 217, 46, 32) then play = false; step() end
  if button("MIX", 132, 217, 46, 32) then random(); play = true end
  if button("CLEAR", 182, 217, 54, 32) then clear(); play = false end
end
