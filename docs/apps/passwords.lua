-- name: Passwords
-- version: 1
-- api: 1
-- by: M5Shark
-- about: Makes strong passwords
-- icon: 0000000000000000000000000000007ffff8fffffcc0000cd5540cce380cdf7c0cce380cd554ecc000ecc0000cfffffc7ffff8000000000000000000000000000000
-- kind: tool
-- more: Makes a new password from the chip's own random noise. Pick the length and the style. It is only shown on this screen: never kept, never sent. EASY makes one you can read out loud.
local size, signs, easy = load("size", 16), load("signs", true), load("easy", false)
local word, bits = "", 0
local LOW, UP, NUM, SIGN = "abcdefghijkmnpqrstuvwxyz", "ABCDEFGHJKLMNPQRSTUVWXYZ", "23456789", "!?#$%&*+-=@"
local C, V = "bdfghjklmnprstvz", "aeiou"
local function pick(s) local i = rnd(#s); return s:sub(i, i) end
local function make()
  local t = {}
  if easy then
    bits = 0
    while #table.concat(t) + 5 <= size do
      if #t > 0 then t[#t + 1] = "-" end
      t[#t + 1] = pick(C) .. pick(V) .. pick(C) .. pick(V); bits = bits + 2 * math.log(#C * #V, 2)
    end
    t[#t + 1] = pick(NUM); bits = bits + 3
  else
    local all = LOW .. UP .. NUM .. (signs and SIGN or "")
    local kinds = {LOW, UP, NUM, signs and SIGN or nil}
    repeat                                             -- until every kind is in it
      for i = 1, size do t[i] = pick(all) end
      local whole = true
      for _, k in ipairs(kinds) do
        local has = false
        for i = 1, size do if k:find(t[i], 1, true) then has = true end end
        whole = whole and has
      end
    until whole
    bits = size * math.log(#all, 2)
  end
  word = table.concat(t)
end
make()

function update()
  cls()
  box(6, 6, 228, 92, EDGE); rect(6, 6, 24, 2, MAIN); rect(6, 6, 2, 24, MAIN); rect(210, 96, 24, 2, MAIN); rect(232, 74, 2, 24, MAIN)
  local per = easy and 10 or 12
  local lines = math.ceil(#word / per)
  local high = math.min(30, 90 // lines)
  local y = 53 - lines * high // 2
  for i = 1, lines do text(word:sub((i - 1) * per + 1, i * per), 120, y + (i - 1) * high + (lines < 4 and 3 or 0), WHITE, 3, "middle") end
  local good = bits >= 100 and "Very strong" or bits >= 72 and "Strong" or bits >= 50 and "Fair" or "Weak"
  for i = 0, 19 do rect(8 + i * 8, 110, 6, 8, bits > i * 6 and (bits < 50 and WARN or MAIN) or DARK) end
  text(good, 232, 106, bits < 50 and WARN or SOFT, 2, "right")
  text("Length", 8, 134, SOFT, 2); text(size, 128, 126, WHITE, 4, "middle")
  if button("-", 176, 126, 27, 32) and size > 8 then size = size - 1; save("size", size); make() end
  if button("+", 207, 126, 27, 32) and size < 32 then size = size + 1; save("size", size); make() end
  if button("EASY", 6, 170, 110, 32, easy) then easy = not easy; save("easy", easy); make() end
  if button("SIGNS", 124, 170, 110, 32, signs and not easy) then signs = not signs; easy = false; save("signs", signs); save("easy", easy); make() end
  if button("NEW", 6, 210, 228, 36, true) then make() end
end
