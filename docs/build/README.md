# M5Shark V8 page

The page is `docs/index.html`. It needs no server code. The device screen on it works: menus, eight tools and Snake.

## Open it on your computer

```bash
python3 -m http.server 8000 -d docs
```

Then open http://localhost:8000 in Chrome or Edge.

## Change it

Edit `page.html`, `page.css`, `page.js`, `flash.js` or `data.json` (menus and tools) in this folder, then make `index.html` again:

```bash
python3 docs/build/build.py
```

`icons.py` makes the menu icons and needs ffmpeg. `font.py` makes the pixel letters and needs fontTools.

## The installer

The page installs the public firmware in `docs/flash/r160` over USB with [esptool-js](https://github.com/espressif/esptool-js) (Apache 2.0). It needs Chrome or Edge on a computer.

Before it writes, it reads what is on the M5Shark. If that is newer than the public version, or a different build with the same number, it changes nothing and asks first.

For a new release, put the four files in `docs/flash/<version>`, change `V` in `build.py` and run it.

`test-flash.html` runs the installer with a pretend M5Shark (`fake-m5shark.js`). `test-calm.html` shows the page without USB and with less motion. The installer has not been tried on a real M5Shark yet.
