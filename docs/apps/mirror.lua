-- name: Mirror
-- version: 1
-- api: 1
-- by: M5Shark
-- about: One line becomes a pattern
-- icon: 00000000000000400000c00000c000014fc001498020ce003848001a00000a82c00a02400000a000482001cc10064a000fca00000c00000c00000800000000000000
-- kind: fun
-- more: Draw with a finger and the line is mirrored around the middle, two to sixteen times. Change the pen and the shade as you go. Every scribble looks planned.
local FOLDS, PENS, INKS = {2, 4, 8, 12, 16}, {1, 2, 4}, {MAIN, WHITE, SOFT, DIM}
local fold, pen, ink = 3, 2, 1
local px, py, fresh, drawn, turns = nil, nil, true, false, {}
local function folds()
  turns = {}
  local n = FOLDS[fold] // 2
  for i = 0, n - 1 do local a = i * 2 * math.pi / n; turns[#turns + 1] = {math.cos(a), math.sin(a)} end
end
folds()
local CX, CY, R = 120, 107, 106
local function stroke(x0, y0, x1, y1)
  local far = math.max(math.abs(x1 - x0), math.abs(y1 - y0))
  local p, c = PENS[pen], INKS[ink]
  for i = 0, far, math.max(1, p // 2) do
    local k = far == 0 and 0 or i / far
    local x, y = x0 + (x1 - x0) * k - CX, y0 + (y1 - y0) * k - CY
    if x * x + y * y < (R - 3) ^ 2 then
      for _, t in ipairs(turns) do
        local a, b = x * t[1] - y * t[2], x * t[2] + y * t[1]
        rect(CX + a - p / 2 + 0.5, CY + b - p / 2 + 0.5, p, p, c); rect(CX - a - p / 2 + 0.5, CY + b - p / 2 + 0.5, p, p, c)
      end
    end
  end
end

function update()
  if fresh then cls(); circle(CX, CY, R, EDGE); fresh = false; drawn = false; text("Draw here", CX, CY - 8, DIM, 2, "middle") end
  local x, y = finger()
  if x and y < 214 then
    if not drawn then rect(CX - 50, CY - 10, 100, 20, BLACK); drawn = true end
    stroke(px or x, py or y, x, y); px, py = x, y
  else px, py = nil, nil end
  rect(0, 215, W, 37, BLACK)
  if button("x" .. FOLDS[fold], 4, 217, 46, 32) then fold = fold % #FOLDS + 1; folds() end
  if button("", 54, 217, 46, 32) then pen = pen % #PENS + 1 end
  disc(77, 233, PENS[pen] + 1, WHITE)
  if button("", 104, 217, 46, 32) then ink = ink % #INKS + 1 end
  rect(114, 226, 26, 14, INKS[ink])
  if button("CLEAR", 154, 217, 82, 32) then fresh = true end
end
