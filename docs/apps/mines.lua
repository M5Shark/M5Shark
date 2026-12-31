-- name: Mines
-- version: 1
-- api: 1
-- by: M5Shark
-- about: Open the field, not a mine
-- icon: 00000000300000300000300000300008304005fe8003ff00063f80063f80063f807ffff87ffff807ff8007ff8007ff8003ff0005fe80083040003000003000000000
-- kind: game
-- more: A number tells how many mines touch that square. Open every square that has none. Press FLAG to mark the ones you are sure of. The first square is always safe.
local COLS, ROWS, S, MINES, X, Y = 10, 10, 21, 14, 15, 36
local best = load("best")
local mine, near, open, flag, state, began, took, flags, left, marking, new
local function start() mine, near, open, flag = {}, {}, {}, {}; state, took, flags, left, marking, new = "new", 0, 0, COLS * ROWS - MINES, false, false end
start()
local function around(i, f)
  local c, r = (i - 1) % COLS, (i - 1) // COLS
  for dr = -1, 1 do for dc = -1, 1 do
    local a, b = c + dc, r + dr
    if (dr ~= 0 or dc ~= 0) and a >= 0 and b >= 0 and a < COLS and b < ROWS then f(b * COLS + a + 1) end
  end end
end
local function lay(first)
  local safe = {[first] = true}; around(first, function(j) safe[j] = true end)
  local n = 0
  while n < MINES do local i = rnd(COLS * ROWS); if not mine[i] and not safe[i] then mine[i] = true; n = n + 1 end end
  for i = 1, COLS * ROWS do local k = 0; around(i, function(j) if mine[j] then k = k + 1 end end); near[i] = k end
  state, began = "play", now()
end
local function reveal(i)
  local todo = {i}
  while #todo > 0 do
    local j = table.remove(todo)
    if not open[j] and not flag[j] then
      open[j] = true; left = left - 1
      if near[j] == 0 then around(j, function(k) if not open[k] then todo[#todo + 1] = k end end) end
    end
  end
  if left == 0 then
    state = "won"
    if not best or took < best then best, new = took, true; save("best", best) end
  end
end
local function press(i)
  if state == "new" then if marking then return end lay(i) end
  if open[i] then return end
  if marking then flag[i] = not flag[i] or nil; flags = flags + (flag[i] and 1 or -1)
  elseif flag[i] then return
  elseif mine[i] then open[i] = true; state = "lost"
  else reveal(i) end
end
local SHADE = {SOFT, MAIN, WHITE, WARN, WARN, WARN, WARN, WARN}

function update()
  cls()
  if state == "play" then took = (now() - began) // 1000 end
  disc(18, 15, 5, MAIN); text(MINES - flags, 30, 7, WHITE, 2); text(took, 86, 7, SOFT, 2, "middle")
  if button("FLAG", 110, 2, 56, 27, marking) then marking = not marking end
  if button("NEW", 172, 2, 54, 27) then start() end
  local tx, ty = tapped()
  if tx and (state == "new" or state == "play") then
    local c, r = (tx - X) // S, (ty - Y) // S
    if c >= 0 and r >= 0 and c < COLS and r < ROWS then press(r * COLS + c + 1) end
  end
  for i = 1, COLS * ROWS do
    local x, y = X + (i - 1) % COLS * S, Y + (i - 1) // COLS * S
    if open[i] then
      if mine[i] then rect(x, y, S - 1, S - 1, WARN); disc(x + 10, y + 10, 5, BLACK)
      else
        box(x, y, S - 1, S - 1, DARK)
        if near[i] > 0 then text(near[i], x + 11, y + 2, SHADE[near[i]], 2, "middle") end
      end
    else
      rect(x, y, S - 1, S - 1, EDGE); rect(x, y, S - 1, 1, DIM); rect(x, y, 1, S - 1, DIM)
      if flag[i] then rect(x + 7, y + 4, 2, 12, WHITE); rect(x + 9, y + 4, 6, 6, MAIN)
      elseif mine[i] and state == "lost" then disc(x + 10, y + 10, 4, WARN)
      elseif mine[i] and state == "won" then disc(x + 10, y + 10, 4, MAIN) end
    end
  end
  if state == "won" or state == "lost" then
    rect(36, 110, 168, 60, BLACK); box(36, 110, 168, 60, state == "won" and MAIN or WARN)
    text(state == "won" and "Field clear!" or "That was a mine", 120, 119, WHITE, 2, "middle")
    text(state == "won" and (took .. " s" .. (new and ", new best" or ", best " .. best)) or "NEW starts again", 120, 142, SOFT, 2, "middle")
  end
end
