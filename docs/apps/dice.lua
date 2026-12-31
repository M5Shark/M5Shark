-- name: Dice
-- version: 1
-- api: 1
-- by: M5Shark
-- about: One to six dice, or a coin
-- icon: 0000003ffff07ffff86000186000186703986703986703986000186078186078186078186078186000186703986703986703986000186000187ffff83ffff0000000
-- kind: fun
-- more: Tap to roll. Pick how many dice you need, or flip a coin. The numbers come from the chip's own random noise, so they are fair.
local many, coin = load("many", 2), load("coin", false)
local face, roll, last, spin = {}, 0, {}, 0
for i = 1, 6 do face[i] = i end
local PIPS = {{5}, {1, 9}, {1, 5, 9}, {1, 3, 7, 9}, {1, 3, 5, 7, 9}, {1, 3, 4, 6, 7, 9}}
local PLACE = {{{120, 96}}, {{66, 96}, {174, 96}}, {{66, 56}, {174, 56}, {120, 142}}, {{66, 52}, {174, 52}, {66, 144}, {174, 144}},
  {{52, 50}, {188, 50}, {120, 97}, {52, 144}, {188, 144}}, {{44, 54}, {120, 54}, {196, 54}, {44, 138}, {120, 138}, {196, 138}}}
local function die(cx, cy, s, v, hot)
  local r = s // 2
  rect(cx - r + 3, cy - r, s - 6, s, hot and EDGE or DARK); rect(cx - r, cy - r + 3, s, s - 6, hot and EDGE or DARK)
  rect(cx - r + 3, cy - r, s - 6, 2, MAIN); rect(cx - r + 3, cy + r - 2, s - 6, 2, DIM); rect(cx - r, cy - r + 3, 2, s - 6, MAIN); rect(cx + r - 2, cy - r + 3, 2, s - 6, DIM)
  for _, p in ipairs(PIPS[v]) do disc(cx + ((p - 1) % 3 - 1) * s * 0.28, cy + ((p - 1) // 3 - 1) * s * 0.28, s // 11, WHITE) end
end
local function sum() local n = 0; for i = 1, many do n = n + face[i] end return n end

function update(dt)
  cls()
  if roll > 0 then
    roll = roll - dt; spin = spin + dt
    if spin > 0.07 then spin = 0; for i = 1, 6 do face[i] = rnd(6) end end
    if roll <= 0 then table.insert(last, 1, coin and (face[1] > 3 and "H" or "T") or sum()); last[13] = nil end
  end
  local hot = roll > 0
  if coin then
    local w = hot and math.abs(math.cos(roll * 14)) or 1
    for i = -52, 52, 1 do local k = math.sqrt(52 * 52 - i * i) * w; rect(120 - k, 96 + i, k * 2, 1, EDGE) end
    if w > 0.9 then circle(120, 96, 52, MAIN); circle(120, 96, 46, DIM); text(face[1] > 3 and "HEADS" or "TAILS", 120, 84, WHITE, 3, "middle") end
  else
    local s = many == 1 and 104 or many == 2 and 88 or many < 5 and 72 or 60
    for i = 1, many do local p = PLACE[many][i]; die(p[1] + (hot and rnd(-3, 3) or 0), p[2] + (hot and rnd(-3, 3) or 0), s, face[i], hot) end
  end
  if not coin and many > 1 and many ~= 3 and many ~= 5 then text(hot and "" or sum(), 120, many == 6 and 85 or many == 2 and 150 or 86, MAIN, many == 6 and 2 or 3, "middle")
  elseif not coin and many > 1 and not hot then text(sum(), 234, 86, MAIN, 3, "right") end
  text(table.concat(last, "  "), 120, 186, SOFT, 1, "middle")
  if button("-", 6, 202, 32, 44) and many > 1 then many, coin, last = many - 1, false, {}; save("many", many); save("coin", false) end
  if button("+", 42, 202, 32, 44) and many < 6 then many, coin, last = many + 1, false, {}; save("many", many); save("coin", false) end
  if button("COIN", 78, 202, 50, 44, coin) then coin, last = not coin, {}; save("coin", coin) end
  local press = button(coin and "FLIP" or "ROLL", 132, 202, 102, 44, not hot)
  local x, y = tapped()
  if (press or (y and y < 180)) and not hot then roll = 0.7 end
end
