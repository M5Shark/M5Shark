-- name: Trip
-- version: 1
-- api: 1
-- by: M5Shark
-- about: Distance, time and speed
-- icon: 0006000007800007e00007f80007f000ffc001070002060002060002060001060000fe000001000000801c00803e008077010063fe007700003e00001c0000000000
-- uses: gps
-- kind: tool
-- more: Counts how far you go by foot, bike or car, with the time, the average and the top speed. PAUSE stops the count. The trip is kept when you leave, and nothing about where you were is saved.
local metres, secs, top, going = load("metres", 0.0), load("secs", 0.0), load("top", 0.0), false
local total, kept, sure = load("total", 0.0), 0, 0
local function keep() save("metres", metres); save("secs", secs); save("top", top); save("total", total); kept = 0 end
local function far(m) return m < 1000 and string.format("%d", m // 1) or string.format(m < 100000 and "%.2f" or "%.1f", m / 1000), m < 1000 and "m" or "km" end
local function clock(s) s = s // 1; return s < 3600 and string.format("%d:%02d", s // 60, s % 60) or string.format("%d:%02dh", s // 3600, s // 60 % 60) end
local function cell(x, y, name, value, unit)
  rect(x, y, 111, 46, DARK); rect(x, y, 2, 46, MAIN)
  text(name, x + 8, y + 5, SOFT, 1); text(value, x + 8, y + 18, WHITE, 3); if unit then text(unit, x + 107, y + 5, DIM, 1, "right") end
end

function update(dt)
  cls()
  local g = gps()
  sure = math.max(0, sure - dt)
  if going and g.fix then
    metres, total = metres + g.metres, total + g.metres
    secs = secs + dt
    if g.kmh > top and g.kmh < 400 then top = g.kmh end
    kept = kept + dt; if kept > 20 then keep() end
  end
  local n, unit = far(metres)
  text(g.fix and (going and "Counting" or "Ready") or not g.on and "No GPS module found" or "Looking for satellites" .. ("."):rep(now() // 500 % 4), 6, 3, g.fix and WHITE or WARN, 2)
  text(g.sats .. " sat", 234, 3, SOFT, 2, "right")
  text(n, 188, 30, MAIN, #n > 5 and 5 or 6, "right"); text(unit, 196, 54, SOFT, 3)
  cell(6, 92, "TIME", clock(secs)); cell(123, 92, "SPEED NOW", g.fix and string.format("%.0f", g.kmh) or "--", "km/h")
  cell(6, 144, "AVERAGE", secs > 5 and string.format("%.1f", metres / secs * 3.6) or "--", "km/h"); cell(123, 144, "TOP", string.format("%.0f", top), "km/h")
  local t, u = far(total); text("All trips together: " .. t .. " " .. u, 120, 197, SOFT, 2, "middle")
  if button(going and "PAUSE" or "START", 6, 218, 146, 30, not going) then going = not going; keep() end
  if button(sure > 0 and "SURE?" or "RESET", 158, 218, 76, 30) then
    if sure > 0 then metres, secs, top, going, sure = 0.0, 0.0, 0.0, false, 0; keep() else sure = 3 end
  end
end
