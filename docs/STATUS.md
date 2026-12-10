# Status

Goal: a firmware that works exactly like the stock one, but better, that is easy to edit and
extend, and that fixes the device's main bugs.

## How it is built

The stock firmware stays in charge of everything that works (camera pipeline, recording, files,
USB, menu navigation and settings logic). Our C code (`mod/src`) is injected into a free cave of
the code image and hooked at chosen call sites (`mod/hooks.py`). Every hook falls back to the stock
behaviour when it does not know what to do, so the device keeps working even where our code has
nothing to add.

## Ours today (v25)

| Area | State |
|---|---|
| Menus (Video / Still / Playback / Setup, sub-menus, date/time, pop-ups, USB) | redrawn at 1.5×: vector panels and pills, hi-res icons, anti-aliased font |
| Menu rows | show each setting's current value (asked from the firmware's own settings code) |
| Menu texts | override table (`src/strings.c`): "Shut" → "Off", shorter names… |
| Live view status icons | battery, charging, SD, mode, record, play/pause, timers, lock, volume, OK pills: hi-res; others stock |
| Recording timer, date stamp, text badges (resolution, photo count, playback speed) | our font on a pill |
| Message cards ("Insert an SD card", "SD card full", "Battery low", connect to PC…) | our card and font, no stock blue panel; crosshair hidden while a card is up |
| Overlays | crosshair (4 styles), grid (thirds / fine), stock Line Assist as AA lines; also on HDMI |
| Freeze | hold DOWN in live view: the picture freezes (icons/timer stay live), hold again to resume |
| Mod settings menu | hold UP in live view; values saved with the firmware's config at power off |


Everything above is checked on the PC on every build: `mod/audit.py` (68 screens against the layout rules), `mod/verify.py` (16 menu screens, real
firmware code), `mod/test_system.py` (display path, keys, mod menu, settings, status icons),
`mod/perf.py` (cost per frame: ~0.6 M instructions).

## Still drawn by stock code (inventory, v25)

| What | Where | Plan |
|---|---|---|
| Firmware upgrade screens | 0x129E1, 0x12D17 | left stock on purpose (a crash there could brick) |
| Playback browser: thumbnails, file counter, selection frame, video controls | 0x1D54D, 0x1CA6D | next: needs photos of the device + SD files to emulate |
| Audio playback screen | 0x16119 (AUDIO_REC_BG.JPG) | rarely seen; after playback |
| Date stamp mode 3 (two lines, right) | 0x7874 | falls back to stock; to redo |
| HDMI output | 0x7D0D (0x5E78, 0x60A0, 0x7464, 0x7BA4) | stock icons over HDMI; overlays already ours |
| Boot / power-off logos | JPEG slots | already custom images |
| Dashcam leftovers: GPS speed "0.0 km/h" (0x5AA4), lane guide calibration (0x8090), digit counters (0x60F4 flags 0x29/0x2A) | — | unreachable on this device (no GPS; no writer found) |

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
