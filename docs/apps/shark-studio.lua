-- name: Shark Studio
-- version: 1
-- api: 1
-- by: M5Shark
-- about: Make your own apps
-- icon: ffff00ffff00e03f00e03f00ffff00ffff00c00000c00000cffffccffffcce071cce071ccffffccffffcc00000c00000cfff00cfff00ce1f00ce1f00cfff00cfff00
-- kind: tool
-- more: Shark Studio is our app maker. Put blocks together or write code, watch your app run on a picture of the M5Shark, then send it over Bluetooth or save it for the SD card. This app shows the address and a code to scan.
local CODE = [[
#######..##..###.####.#######
#.....#......#####..#.#.....#
#.###.#.##.###.#...#..#.###.#
#.###.#.#.###.##.#....#.###.#
#.###.#.##..#..######.#.###.#
#.....#.####..........#.....#
#######.#.#.#.#.#.#.#.#######
........###.#.#.#..##........
#.#####...##....####..#####..
....#..#.#.#####.###.####...#
..#.#####.########..###......
##........####.#...#..#.##.#.
#.##.##...###.##.#..#..#.##..
..#.....#.#.#..##..######...#
#.##.####.##.....##.#..####..
######.##.###.#.#...##..#..#.
.###..#...#.#....#.......##..
#.#....####.####...######.#.#
#...###.#....####...#...#.#..
#.#..#...##..#..#.##.......#.
#...#.#.##..#.#..#..#####.###
........#.#.........#...#####
#######...#.#..##..##.#.###..
#.....#.####..#.#..##...#..#.
#.###.#.#.###....#..#####.##.
#.###.#.##.##.#.#.##.....####
#.###.#.###.#.###...#.######.
#.....#..#.#.###..#.#..#.#.#.
#######.###.#....#.#.##.###..]]

function update(dt)
  cls()
  text("MAKE YOUR OWN APPS", W // 2, 8, MAIN, 2, "middle")
  rect(30, 30, 181, 181, WHITE)
  art(CODE, 48, 48, BLACK, 5)
  text("Scan it, or open it on a PC", W // 2, 219, SOFT, 1, "middle")
  text("sharkdevices.com/studio", W // 2, 235, WHITE, 1, "middle")
end
