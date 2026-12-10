# Status

Goal: a firmware that works exactly like the stock one, but better, that is easy to edit and
extend, and that fixes the device's main bugs.

## How it is built

The stock firmware stays in charge of everything that works (camera pipeline, recording, files,
USB, menu navigation and settings logic). Our C code (`mod/src`) is injected into a free cave of
the code image and hooked at chosen call sites (`mod/hooks.py`). Every hook falls back to the stock
behaviour when it does not know what to do, so the device keeps working even where our code has
nothing to add.

## Ours today (v19)

| Area | State |
|---|---|
| Menus (Video / Still / Playback / Setup, sub-menus, date/time, pop-ups, USB) | redrawn at 1.5×: vector panels and pills, hi-res icons, anti-aliased font |
| Menu rows | show each setting's current value (asked from the firmware's own settings code) |
| Menu texts | override table (`src/strings.c`): "Shut" → "Off", shorter names… |
| Live view status icons | battery, charging, SD, mode, record, play/pause, timers, lock, volume, OK pills: hi-res; others stock |
| Recording timer, date stamp | our font on a pill, in the user's date format |
| Overlays | crosshair (4 styles), grid (thirds / fine), stock Line Assist as AA lines; also on HDMI |
| Freeze | hold DOWN in live view: the picture freezes (icons/timer stay live), hold again to resume |
| Mod settings menu | hold UP in live view; values saved with the firmware's config at power off |
| Key HUD | debug: shows the key index and hold time of every press |

Everything above is checked on the PC on every build: `mod/audit.py` (50 screens against the layout rules), `mod/verify.py` (16 menu screens, real
firmware code), `mod/test_system.py` (display path, keys, mod menu, settings, status icons),
`mod/perf.py` (cost per frame: ~0.6 M instructions).

## Editing

* colours / sizes: `mod/src/theme.h`
* texts: `mod/src/strings.c` (ids in `docs/strings_en.txt`)
* new feature: one file in `mod/src/features/`, listed in `features.c` + `hooks.py` (see `mod/README.md`)
* see the result: `python mod/preview.py` → `preview/index.html` (~10 s)
* build: `python build.py firmware/stock_dump.bin` → `out/gp_cardvr_upgrade.bin`

## Waiting for the device

* (done) keys: camera 0, MODE 2, OK 3, DOWN 4, UP 5
* whether the selection bar shows after ▲/▼ (it was missing in a Test 3 photo)
* photos of: live view, recording, Setup tab, playback, thumbnails, to check the new drawing

## Next

* the **bug list** of the device (needed: each fix is found in the firmware code)
* playback / thumbnail screens (drawn outside the menu module, not restyled yet)
* HDMI output path (`0x7D0D`) does not get the overlays yet
* battery percentage (ADC sum at `0x16A38C+0xC`, needs a calibration from the device)
