-- name: Best Spot
-- version: 1
-- api: 1
-- by: M5Shark
-- about: Where is your Wi-Fi best?
-- icon: 00000000fc0003ff000703800601800c00c00c30c01878601878601878600c30c00c00c007ff8007ff8003ff0001fe0000fc000078000078000030003f33f03f03f0
-- uses: wifi
-- kind: tool
-- more: Pick your Wi-Fi, then walk around. The big number shows how strong it is right here, the curve what it was on the way. MARK remembers a place, so you find the best spot for a desk or a camera. It only listens.
local mine, seen, marks, path, level, page = nil, {}, {}, {}, nil, 0
local function share(rssi) return math.max(0, math.min(100, 2 * (rssi + 100))) end
local function mean(p) return p > 74 and "Very good" or p > 54 and "Good" or p > 34 and "Usable" or "Weak" end

local function list(nets, age)
  text("Pick your Wi-Fi", 6, 4, WHITE, 2)
  if not age then text("Listening" .. ("."):rep(now() // 400 % 4), 6, 40, SOFT, 2) return end
  if #nets == 0 then text("Nothing heard here yet", 6, 40, SOFT, 2) return end
  local pages = (#nets + 5) // 6
  page = math.min(page, pages - 1)
  for i = 1, 6 do
    local n = nets[page * 6 + i]
    if n then
      local y = 26 + (i - 1) * 32
      rect(6, y, 228, 28, DARK); rect(6, y, 2, 28, MAIN)
      text(n.name ~= "" and n.name:sub(1, 22) or "(no name)", 14, y + 6, n.name ~= "" and WHITE or SOFT, 2)
      for b = 0, 3 do rect(206 + b * 6, y + 20 - b * 4, 4, 4 + b * 4, share(n.rssi) > b * 25 and MAIN or EDGE) end
      local x, ty = tapped()
      if x and ty >= y and ty < y + 28 then mine, marks, path = n, {}, {} end
    end
  end
  if pages > 1 and button("MORE " .. page + 1 .. "/" .. pages, 6, 222, 228, 26) then page = (page + 1) % pages end
end

local last
function update()
  cls()
  local nets, age = wifi()
  if not mine then list(nets, age) return end
  if age and (not last or age < last) then             -- a new round of listening
    level = nil
    for _, n in ipairs(nets) do if n.mac == mine.mac then level = n.rssi end end
    path[#path + 1] = level and share(level) or 0
    if #path > 57 then table.remove(path, 1) end
  end
  last = age
  text(mine.name ~= "" and mine.name:sub(1, 24) or mine.mac, 6, 4, WHITE, 2)
  text("Channel " .. mine.ch, 6, 22, SOFT, 1)
  if level then
    local p = share(level)
    text(p, 114, 38, p < 35 and WARN or MAIN, 6, "right"); text("%", 121, 62, SOFT, 3)
    text(mean(p), 232, 50, WHITE, 2, "right"); text(level .. " dBm", 232, 70, SOFT, 2, "right")
  else text("Not heard here", 6, 52, WARN, 2) end
  box(6, 98, 228, 62, EDGE)
  for i, p in ipairs(path) do local h = p * 58 // 100; rect(8 + (i - 1) * 4, 158 - h, 3, h, i == #path and WHITE or DIM); rect(8 + (i - 1) * 4, 158 - h, 3, 1, MAIN) end
  local best = 0
  for _, m in ipairs(marks) do best = math.max(best, m) end
  for i = 1, 5 do
    local x = 6 + (i - 1) * 46
    box(x, 168, 44, 40, marks[i] and marks[i] == best and MAIN or EDGE)
    text(i, x + 4, 171, SOFT, 1); if marks[i] then text(marks[i], x + 23, 183, marks[i] == best and MAIN or WHITE, 2, "middle") end
  end
  if button("MARK", 6, 216, 110, 32, level ~= nil and #marks < 5) and level and #marks < 5 then marks[#marks + 1] = share(level) end
  if button("CLEAR", 122, 216, 54, 32) then marks = {} end
  if button("LIST", 180, 216, 54, 32) then mine = nil end
end
