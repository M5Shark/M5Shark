# Apps for the M5Shark

Small apps in one text file. The iPhone app puts them on the SD card, or copy `name.lua` into the folder `APPS` on the card.
Then open **Apps** on the M5Shark. Needs firmware R160 or newer.

An app runs in a closed box. It draws, feels a finger and keeps a few values. It has no access to files, the internet, Bluetooth or any attack.
If it hangs, it is closed after 3 seconds. **BACK** always works.

The easy way is [Shark Studio](https://sharkdevices.com/studio/), our app maker in the browser: blocks or code, and the app runs right away on a picture of the M5Shark. This page is for writing an app by hand.

## A whole app

```lua
-- name: Counter
-- version: 1
-- api: 1
-- by: You
-- about: Counts your taps
local n = load("n", 0)

function update(dt)
  cls()
  text(n, W // 2, 70, WHITE, 6, "middle")
  if button("TAP", 20, 180, 130, 50, true) then n = n + 1; save("n", n) end
  if button("ZERO", 160, 180, 60, 50) then n = 0; save("n", n) end
end
```

`update(dt)` is called about 30 times a second. `dt` is the time since the last call, in seconds.

## The first lines

| Line | |
|---|---|
| `name` | up to 24 letters |
| `version` | 1, 2, 3 … A higher number shows as an update |
| `api` | 1 |
| `by`, `about` | who made it, and one short line |
| `uses` | only if needed: `gps`, `wifi`, or both |
| `icon` | 22 x 22 dots as 132 letters, made by `tools/apps/icons.py` |

The file name is the app's own name on the card: small letters, numbers and `-`, up to 24, for example `my-app.lua`. A file has up to 64 KB, an app 512 KB of memory.

## What an app can do

The screen is `W` x `H` = 240 x 252 dots. Colours: `BLACK DARK EDGE DIM SOFT MAIN WHITE WARN`. They follow the theme.

| | |
|---|---|
| `cls(colour)` | clears the screen |
| `rect(x, y, w, h, colour)` `box(…)` | filled, or only the frame |
| `line(x1, y1, x2, y2, colour)` `dot(x, y, colour)` | |
| `disc(x, y, r, colour)` `circle(…)` | filled, or only the edge |
| `text(what, x, y, colour, size, "left" / "middle" / "right")` | size 1 to 12, 2 if left out |
| `textw(what, size)` | how wide that text is |
| `art("##.\n.##", x, y, colour, scale)` | a small picture from letters |
| `button(label, x, y, w, h, lit)` | draws a button, true when it was tapped |
| `tapped()` `finger()` | x, y of a tap, or of the finger while it is down. Otherwise `nil` |
| `swipe()` | `"up" "down" "left" "right"` or `nil` |
| `now()` | milliseconds since the start |
| `rnd(6)` `rnd(0, 9)` | a fair number from the chip's own noise |
| `save(name, value)` `load(name, other)` | numbers, text, true or false. 4 KB for each app |
| `battery()` | percent, or `nil` |
| `quit()` | closes the app |

With `-- uses: gps`: `gps()` gives a table with `on fix sats lat lon kmh alt course time metres`. `metres` is the way since you last asked.
With `-- uses: wifi`: `wifi()` gives the networks around, strongest first (`name mac rssi ch open`), and how many milliseconds old that is.

The language is [Lua 5.5](https://www.lua.org/manual/5.5/) with `string`, `table` and `math`.

## Try it on a computer

`tools/apps/build.sh` makes a simulator with the same code as the device. `tools/apps/out/sim my-app.lua play.txt pictures` runs the app and takes pictures. The first lines of `tools/apps/sim.cpp` say what goes in `play.txt`.
`tools/apps/pack.py` tests all apps in this folder and makes `catalog.json` for the iPhone app.

## Put your app into the Shark store

The Shark store is the list in this folder. The M5Shark app and Shark Studio show it, and a new app appears there by itself.

1. Open your app in [Shark Studio](https://sharkdevices.com/studio/) and press **Share**. An app written by hand works too: press **Open a file**.
2. It needs a name of its own, one short line, who made it, an icon and a picture. The page says what is missing.
3. Press **Copy it and open GitHub**, paste it there and press **Create**. Without GitHub: save it and mail the file to support@m5shark.com.

We look at every app before it goes in. It has to be your own work, and by sharing it you let everyone use and change it. For a new version, raise `version` and share it again.
No apps that trick, track or harm people, and nothing from other games or brands.

## SharkDeck

The apps in `sharkdeck/` are for the SharkDeck. The iPhone app puts them into its `Drop` folder, and they start in its APPS tab. They only listen.
