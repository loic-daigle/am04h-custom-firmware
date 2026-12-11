# Status

Goal: a firmware that works exactly like the stock one, but better, that is easy to edit and
extend, and that fixes the device's main bugs.

## How it is built

The stock firmware stays in charge of everything that works (camera pipeline, recording, files,
USB, menu navigation and settings logic). Our C code (`mod/src`) is injected into a free cave of
the code image and hooked at chosen call sites (`mod/hooks.py`). Every hook falls back to the stock
behaviour when it does not know what to do, so the device keeps working even where our code has
nothing to add.

## Ours today (v1.0)

Public versions start at v1.0; the development builds before it were v26–v38 (v1.0 = build 38).


| Area | State |
|---|---|
| Menus (Video / Still / Playback / Setup, sub-menus, date/time, pop-ups, USB) | redrawn at 1.5×: vector panels and pills, hi-res icons, anti-aliased font |
| Menu rows | show each setting's current value (asked from the firmware's own settings code) |
| Menu texts | override table (`src/strings.c`): "Shut" → "Off", shorter names… |
| Live view status icons | all reachable icons hi-res (incl. burst, loop, night, anti-shake, parking) |
| Recording timer, date stamp, text badges (resolution, photo count, playback speed) | our font on a pill |
| Message cards ("Insert an SD card", "SD card full", "Battery low", connect to PC…) | our card and font, no stock blue panel; crosshair hidden while a card is up |
| Playback | file name and file date/time on pills (was stock font) |
| USB mode screen (Mass Storage / PC Camera) | our card with icon and hint (was a blue screen) |
| Firmware update screen | centred title, hint, progress bar and % (loads our font before any flash write; stock if it can't) |
| Overlays | crosshair (4 styles), grid (thirds / fine), stock Line Assist as AA lines; also on HDMI |
| Freeze | hold DOWN in live view: the picture freezes (icons/timer stay live), hold again to resume |
| Boot screen | drawn by our code at the panel's native 1024×600 (was a stretched 640×480 JPEG), with the firmware version; JPEG if our assets are missing |
| Power-off screen | ours (dimmed artwork + "Powering off"), was a stretched JPEG |
| Scale | Tools > Scale: bar (round length, bottom centre), or Measure (calipers, UP/DOWN, distance in mm); Tools > Calibrate scale with a ruler (1/2/5/10 mm). Display only |
| PC Camera name | "USB Microscope" by "Annlov" (was "GENERAL - UVC ") |
| Settings logic | our engine runs the firmware settings itself (`mod/src/menu.c`, table `setting_t`): video resolution, exposure (live preview, MODE restores), date stamps, photo size (honest labels: "16M (upscaled)"... "1920x1080 (sensor)"), burst, quality, sharpness, ISO, auto off, screen saver, light frequency (applied to the sensor), line assist. Same getters/setters as stock. Still stock: date/time editor, language, format, default, version, playback delete/protect |
| White balance | new setting (Video and Photo pages): config byte 0x3E, applied live through 0x36AF1 and at video start (stock forced auto there, 0x17E12) |
| Settings across updates | the stock updater marks the settings invalid after flashing (0x12F26); `hk_upgrade_save` keeps them valid (works from the update after v33) |
| Menu keys | hold UP/DOWN in any menu, option list or the date editor: repeat after 0.4 s (every 150 ms), faster from 1.5 s (70 ms) and 2.5 s (40 ms, long lists jump 3); stops at the ends while held; paced by the redraw (`hk_keyscan`, 0x109E0; reads the held key from the scanner state 0x1936EA, since the ADC result is shared with the battery channel); no extra step on release |
| Version page | "Custom firmware vNN" and the stock version below |
| Live view corners | one 18-px margin for the visible glyph of every corner / edge icon (glyph insets from the pack, `pent_t.extra`), the time pill and the badges |
| Live date / time | follows the date stamp setting of the mode: hidden when Off, date only for photo "Date" |
| IR remote | 3-bit code on GPIO 0x27/0x2E/0x38, actions in 0x1C439; a remote key now counts as activity (screen saver / auto off, wakes the screen), Play = OK in the menus |
| Digital zoom | `features/zoom.c`: UP/DOWN in the live view, 1x 1.9x 2.5x 3x 4x through the preview scaler steps / starts (0xD1300000); firmware values kept as the 1x base and restored outside the live view; scale bar follows. Tools > UP/DOWN: zoom. See docs/video_outputs.md |
| PC camera quality | `features/uvc.c`: JPEG quality 85 (High) / stock / 95 (Max, capped at 85 with the smaller frame buffers) while the UVC stream runs; last session shown on Setup > Version. See docs/video_outputs.md |
| Motion = activity | `features/motion.c`: live picture reduced every 250 ms to a 16x10 grid (inner area), gain-normalised, against a slowly following reference; >= 2 blocks changed by > 10 = activity (idle time 0, dark screen woken via 0x16A426). Tools > Motion keeps awake: On / Off / Show (readout). Tested: `mod/test_motion.py` |
| Screen saver / auto off | held while recording or playing a video, on HDMI, with a frozen picture or during calibration (`hk_idle`, 0x109DC) |
| Defaults | "Default setting" and first boot: firmware factory values + ours (`mod/src/defaults.c`: 60 Hz, no date stamps, high photo quality) |
| Menu | our own engine and table (`mod/src/menu.c`): tabs mode page / Tools / Setup, reorder, rename, add items; stock items still run the stock code behind them |
| Tools tab | crosshair, grid, status icons, values in menus, hold-DOWN freeze; opened with MODE like the rest of the menu; saved with the firmware's config at power off |


Everything above is checked on the PC on every build: `mod/audit.py` (109 screens against the layout rules), `mod/verify.py` (16 menu screens, real
firmware code), `mod/test_system.py` (display path, keys, settings, status icons), `mod/test_menu.py` (our menu, key by key),
`mod/perf.py` (cost per frame: ~0.6 M instructions).

## Code space

Two caves: 0xB4B50-0xBA4A0 (22.9 KB, ~3.5 KB free) and the dead USB-host stack 0x72270-0x731B8
(3.9 KB, menu.c, ~0.4 KB free); three more dead USB-host ranges (2.7 KB) are proven and unused
(docs/dead_code.md).

## Video outputs (analysed for v31)

* HDMI: 1280×720 (the firmware's only HDMI mode). The screen's 1024×600 frame (camera picture
  already scaled down from 1920×1080, plus our UI) is scaled up again by the display scaler
  (0x71B5/0x7225, queue 0x169E44, frames 0x138000 B). Sharper HDMI would mean feeding 1280×720
  frames to that path: bigger buffers and every screen at a second size. Not done.
* PC Camera (UVC): one format, MJPEG 1280×720 at 30 fps (descriptor at RAM 0x15C894),
  isochronous 1×1024 B per microframe. 1080p would need the webcam task's JPEG encoder and
  buffers reworked (untested hardware path). The LCD shows the USB mode card meanwhile (0x18F25).

## Still drawn by stock code

Only dead dashcam code. HDMI uses the same frame path as the screen (0x81BC), so it shows our UI too. See docs/stock_inventory.md.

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
