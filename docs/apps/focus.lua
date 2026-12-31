-- name: Focus
-- version: 1
-- api: 1
-- by: M5Shark
-- about: Work, then a real break
-- icon: 00780000780000303000fc3803ff1c07878c0e31c01c30e0383070303030303030303f30303f303000303000303000303800701c00e00e01c007878003ff0000fc00
-- kind: tool
-- more: Pick how long you want to work and press START. When the time is up the screen flashes and the break begins by itself. It counts the rounds you finished.
local WORK = {15, 25, 50}
local pick = load("pick", 2)
local rounds = load("rounds", 0)
local rest, running, left, whole, blink = false, false, 0, 0, 0
local function set(minutes) whole = minutes * 60; left = whole end
set(WORK[pick])
local C = {}
for i = 0, 59 do local a = math.rad(i * 6 - 90); C[i] = {math.cos(a), math.sin(a)} end

function update(dt)
  if running then
    left = left - dt
    if left <= 0 then
      if rest then rest, running = false, false; set(WORK[pick])
      else rounds = rounds + 1; save("rounds", rounds); rest = true; set(WORK[pick] == 50 and 10 or 5) end
      blink = 6
    end
  end
  blink = math.max(0, blink - dt)
  local inv = blink > 0 and (blink * 3 // 1) % 2 == 0
  cls(inv and MAIN or BLACK)
  local gone = 60 - math.ceil(left / whole * 60)
  for i = 0, 59 do
    local c, r = C[i], i % 5 == 0 and 78 or 82
    local col = inv and BLACK or i >= gone and (rest and SOFT or MAIN) or EDGE
    line(120 + c[1] * r, 92 + c[2] * r, 120 + c[1] * 89, 92 + c[2] * 89, col)
    line(121 + c[1] * r, 92 + c[2] * r, 121 + c[1] * 89, 92 + c[2] * 89, col)
  end
  local s = math.ceil(left)
  text(string.format("%02d:%02d", s // 60, s % 60), 120, 74, inv and BLACK or WHITE, 5, "middle")
  text(rest and "BREAK" or running and "WORK" or left < whole and "PAUSED" or "READY", 120, 50, inv and BLACK or SOFT, 2, "middle")
  text(rounds == 1 and "1 round done" or rounds .. " rounds done", 120, 122, inv and BLACK or SOFT, 2, "middle")
  for i, m in ipairs(WORK) do
    if button(m .. " min", 6 + (i - 1) * 78, 188, 72, 26, i == pick and not inv) and not running then pick, rest = i, false; save("pick", i); set(m) end
  end
  if button(running and "PAUSE" or "START", 6, 220, 150, 28, not running and not inv) then running = not running; blink = 0 end
  if button("RESET", 162, 220, 72, 28) then running, rest, blink = false, false, 0; set(WORK[pick]) end
end
