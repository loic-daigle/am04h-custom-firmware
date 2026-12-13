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
| IR remote | 3-bit code on GPIO 0x27/0x2E/0x38, actions in 0x1C439 (tail calls hooked); every remote key goes through the key map as the matching front button first (zoom, measuring, calibration from the remote), counts as activity, Play = OK in the menus and the USB menu |
| USB menu / USB modes | own loop 0x1BD9D (called at 0x13420, hooked): its key table (mode 5) had no front UP/DOWN/OK on this board, now given; features draw nothing there (no crosshair or zoom pill) |
| Digital zoom | `features/zoom.c`, **works on the device: 1x / 1.9x / 2.5x, ~100 zooms in and out without a problem.** The live preview is a 1024x600 job on scaler channel 0, set up once by 0x88C1 and run continuously (steps written into it are ignored; re-running the set-up froze the device). Our interrupt sits in front of the firmware's (callback 0x54FC5 hooked at 0x8A70/0x8B60, one wrapper per channel: the dispatcher 0x548E9 passes only the status flags) and at a frame boundary stops the channel with a reset as the firmware always does (0x54F3C; without the reset it sometimes froze on black lines), writes the steps / starts so the window stays inside the picture after every write, and runs it. The scaler enlarges at most 2x per axis (4x and 3x broke it), so no step below 0.5; the downscale filter (+0x34) follows the firmware's rule (on only for an x step above 1.0). Safety: "hung" saved to flash before the first zoom ever; after every change, 1x included, the key task watches the scaler's interrupts and restores the firmware's values on a freeze, zoom then "not available". Not while recording |
| Why it powered off | `features/offlog.c`: the power-off routine (0x14355, hooked at 0x1435A) reads its caller from the stack; the four senders of the power-off message (0x7006: power key 0xF422, auto power off 0xFDA6, G-sensor timer 0x10B06, low battery 0x10C18) note why; direct callers are named (HDMI unplugged 0x107F8, power key held 0x1C6D0, after an update 0x12FB2) or kept as their address. Kept in settings slot 20 with "after USB" (+0x80) within 5 s of the USB screen; no longer shown on Setup > Version (removed at Loic's request, the tracking stays for debugging). Added to trace the power-off after unplugging from PC camera |
| Unplug in PC camera / SD card mode | went back to the live view, then powered off ~1 s later. The USB menu sets "USB session on" (0x16A698) but clears it only if the cable comes out while the menu is up; picking a mode left it set, which arms a "power line gone: shut down" check (0x10075 -> 0xF3CC). `features/idle.c`: cleared when the live view takes over after USB (hk_usb_end at the three 0x13518 calls), plus a 10 s hold-off in hk_pwrkey_up (0x1031A) |
| Dashcam behaviours | `features/dashcam.c`, each one call changed to what the firmware already does in a normal case: no auto-delete of the oldest videos: every new video file's 'make room for a segment' call (0x1FB1C, four places) is a plain check, record if 64 MB is free (the first version forced loop off there and stopped recordings after 2-3 s on cards with less free space than a segment); the timed deleter 0x1FF78 sees plenty of room, HDMI unplug goes back to the screen instead of powering off (0x107F8), parking mode never armed (0x144D2 level 0) and no recording after a G-sensor wake (0xFE32), reverse camera not polled (0x1097A). Settings reset: loop recording and parking off. Tested through the stock routines (test_dashcam.py, --stock reproduces each) |
| USB again without restarting | stock powered off after a USB session, so a replug was never handled. PC camera then replug: its bus-event handler (callback #4, 0x41991) stayed installed (its stop 0x41EE8 is empty) and on "suspend" armed the watchdog for an immediate reset (0x8003 -> 0xD0000028): dark, no off screen. Wrapped so suspend is dropped; default handler 0x3E545 put back when the session ends. SD card then replug froze: likely the USB screen's frame wait (0x133E0: 50 ms, then address 0, clearing the firmware's own code); now 2 s, then a pool frame. Still froze (both modes): on cable in the set-up starts the controller with 0x57D70, which waits with no limit for its reset bit (0xD1100080 bit 18) to clear; after a session (the stop never resets the controller, the bus is suspended) it does not, and the USB task spins forever. hk_usb_start (0x223DC) tries the reset with a 100 ms limit, runs the firmware's own PHY recovery (0xFFEC / 0x22B44, from 'total reinit') when it sticks, and after 3 tries reports the start failed (handled: no USB, no freeze). Diagnostics build: whole CPU taken during the freeze; latest: the firmware's PHY recovery always runs before a restart after a session (`c65c5ce`). `features/usbfix.c`, test_usb.py. **Open: [#1](https://github.com/loic-daigle/am04h-custom-firmware/issues/1)** (rare case, low priority) |
| Recording | Root cause found with the SD log (RECLOG.TXT heap dump, 2026-12-13): the recorder takes nearly all of the ~30 MB heap (9.5 MB FIFO, 6.9 MB vfm, 6/4/2/1 MB buffers) and leaves ~600 KB; the audio then needs 396,192 B in one piece. After a visit to the menus our cached menu icons (20 x 4,624 B and more) sat below the video state's 2 MB / 1 MB buffers, so everything moved ~254 KB up and the top free block (197,804 B) was too small: "MM fail in gp_malloc_align(size=396192)", "Audio Buffer Alloc Fail", Record log 20 19 76. Fix: menu icons freed when leaving the settings menus (`hk_menu_exit`, 0x1BFA6, before the video state allocates) and at every recording start (`hk_enc5`). Audio as in stock (2 s buffers; short USB-audio sizes hung the audio task). Remote record debounced 3 s. Second device log (12:43): booted with the USB cable in (PC mode, then charge), the first recording's audio start did not answer in 5 s ("[avi_audio_record_start] OSMbox ack Fail"), and its 396 KB stayed allocated (`Used 0x1F74CC8 size=396192` in every later dump), so every later start failed (20). Audio-start trace added (`features/audtrace.c`: each step prints when done: buffers 0xE23C, set-ups 0x99BC / 0x99EC, mic ADC 0x2C55C / 0x2C5B0 / 0x2C764 / 0x2C648, reply). `0x9968` frees the audio buffers (stock, on its own failure paths): candidate for the leak once the hang is understood. Trace (12:52, with and without USB): the mic ADC set-up step 0x2C55C took 5.6 s every time: it settles with a busy-wait, 0x30E64(200), 200 waits for a hardware counter (0xC0020070) to advance ~1 ms, in the low-priority audio task while encoder / packer / display are busy (1.5 s on the earlier good recording). Fix: its two tail calls (0x2C58A, 0x2C5A0) sleep 200 ms (RTOS, `hk_adc_settle`), and the recorder waits 15 s instead of 5 for the audio start's reply (0xE0EA, `hk_aud_ackwait`). Device 13:00: the ADC settle now takes 0.4 s and the first recording ran 19 s. After a menu visit the audio still found no 396 KB piece (holes of 139 / 97 / 150 / 198 KB, ~590 KB free in all): our persistent heap use (pack, icons, corner tables, log ring) takes the margin stock has. Fix: `features/audmem.c` gives the six 66 KB audio buffers one block when it fits (stock), else six separate ones, and frees them as taken (hook on 0x9968's free at 0x9982). The audio-start trace (audtrace.c) was removed once it had found the ADC wait. Device 13:09: recordings of 11, 14 and 29 s, also after menu visits (log 1 1 1). **Works.** The front OK button did not stop a recording (the remote did): the stock OK handler (0xF249) toggles only for a release after <= 24 scan ticks and ignores longer ones in the video state; `dispatch` (sdk/system.c) now makes an OK release in the video state a tap, and logs every key event (key, event, length) to RECLOG.TXT. Device 14:33: OK still missed stops in recordings past ~20 s. RECLOG.TXT: the missed presses had no key event at all, only "LCD ON" from the idle task: motion detection (the press shaking the stand, a hand) set KEYS_SEEN (0x16A426, the key task's own press state) mid-press and the press was lost. `idle_activity` now only does that when the screen is dark (0x16A52C). Device 14:42 (hand over the lens, so not motion): OK presses during a recording had no key event; the log shows "msg send err: allocate message block failed (msgQId 0xBCBAA4, msg 0x6000)": the peripheral task's periodic tick (timer set at 0xF4BE, queue 0x1939F0) could not be queued, i.e. that task (keys, idle) was not running for a while. PSCA OVERFLOW storms (preview scaler, display task behind) only while recording: CPU overload suspected. Diagnostics added: every 5 s while recording, `perf:` frames, our OSD ms/frame, longest key-task gap. A second OK within 3 s of a start / stop is ignored (one during a 1.6 s stop started a new recording). Perf log (14:50): 15-23 frames/s shown, our OSD 3-8 ms/frame, **key task max gap 0.8-1.5 s** while recording. Task priorities (create wrapper 0x463B8 adds 3): video encode and software timers 6, display and peripheral (keys) 5, state and audio record 4. The key scan samples the ADC every 8th run (>= 20 ms apart), so taps were missed. `hk_keyscan` raises its own task to 7 once (vTaskPrioritySet 0x47CF8, NULL = itself): did not help, the gaps come from late timer messages. Device 15:30: the stock scan (0xF7E9) needs OK on 2 scans in a row ([0x1936E4] > 1 at 0xF856) and the "stray 2540" readings are the battery channel (every 8th scan), not the mic. Fix: while recording, the display task (a frame every ~50 ms) also runs the stock scan (`rec_keyscan`, `scan_busy` keeps the two tasks apart). Device 15:38: **OK stops at the first press. Done.** |
| Audio off (tried, reverted) | The microscope has no microphone. Packer audio format 0 (context byte +1, the context is at handle+4: the first build wrote handle+1 and broke the packer function table → crash at record start) and no audio task: the packer task (0xD354) writes 6–16 video frames then stalls without audio frames, the app restarts the recording (MOVI0030: 6 frames). Code kept in `encstep.c` (`hk_pack_setup`, `hk_noaudio`), hooks off. A silent-audio feeder would be the way if ever needed |
| Stop feedback | A stop takes 0.4–2.8 s (device log: the app task gets message 0x7001 0–1.9 s late while recording, then encoder / audio / file close). `osd.c`: from an accepted OK / remote press while the timer is drawn red, "Saving…" until the timer is no longer red, then "Saved!" 2 s (10 s cap). Drawn per frame (`feat_recpill`): the stock OSD skips the timer call for a moment during a stop (0x82AA). Whether a press is a stop goes by the screen, not 0x16A3A8 (stays set after a stop) |
| Video file dates | `features/movfile.c` (cave 8) `hk_mov_time` on the six 0x420E4 calls of the mvhd / tkhd / mdhd creation and modification times (0x440D0/DA, 0x43DEC/F6, 0x43F34/3E): the clock (0x450A0) as seconds since 1904 instead of the constant 0xB9E3B1CE (2002-10-29 03:32:30). Local time, no time zone (Windows reads it as UTC) |
| Video file tags | `hk_meta` (0xDDFE → 0xDCF0): only (c)ART "Digital Microscope". Stock: (c)ART / (c)cpy / (c)pub "Generalplus", (c)day "2018-06-27" |
| SD card log | `features/sdlog.c` (cave 7): every firmware log line (0x266DC formats with vsnprintf at 0x2670A) is copied with a timestamp into a 16 KB RAM ring, and appended to `C:\LOG.TXT` (named RECLOG.TXT until 2026-12-13; the notes above use that name) from the key task after a recording event once nothing records, and at power off. File API: open 0x5A750 (0x402), lseek 0x5A6CC, write 0x5A9E8, close 0x5A1AC. Always on in v1.0 (bug reports); a setting to turn it off is a candidate for v1.1 |
| Free memory | Setup > Version shows "RAM free X MB, block Y": free heap and its largest free block, from the allocator's block list (0x1769B0, `features/memstat.c`). After a recording started: "rec block", the largest free block while it ran. Mod heap use: asset pack 66 KB, inflated icons up to ~450 KB (all small, drawn often; the 316 KB boot artwork is freed after boot), corner tables 19 KB. The 508 KB menu fallback buffer is never allocated (audit R6) |
| PC camera screen | `features/pcview.c`: posts `0x65000000` with the live view's mode after `0x17C38(0, 0x107)` (call 0x134C4) and `0x65000000, 6` from `hk_usb_end` (docs/video_outputs.md). **Device 2026-12-13: does not work** — the screen kept the "PC camera" screen (PC stream fine), and after unplugging the USB screen stayed. So the display task's preview is not what shows on the panel in that state (0x6001 arg 2 to 0x1939F0, posted at 0x1344E, is a candidate), and the stop path needs a look. Off by default (slot 27: 0 off, 1 Live); experimental. Issue #5 |
| PC camera quality | `features/uvc.c`: JPEG quality 85 (High) / stock / 95 (Max, capped at 85 with the smaller frame buffers) while the UVC stream runs; last session shown on Setup > Version. See docs/video_outputs.md |
| Motion = activity | `features/motion.c`: live picture reduced every 250 ms to a 16x10 grid (inner area), gain-normalised, against a slowly following reference; >= 2 blocks changed by > 10 = activity (idle time 0, dark screen woken via 0x16A426). Tools > Motion keeps awake: On / Off / Show (readout). Tested: `mod/test_motion.py` |
| Screen saver / auto off | all rules in `features/idle.c`: held while recording or playing a video, on HDMI, with a frozen picture or during calibration (table `holds`, hook 0x109DC); motion and remote keys count as activity (`idle_activity`). Stock timers kept |
| Defaults | "Default setting" and first boot: firmware factory values + ours (`mod/src/defaults.c`: 60 Hz, no date stamps, high photo quality) |
| Key map | `features/keymap.c`: one table says what each key does where (short / hold); actions return 1 to take the key, otherwise the stock handler runs. Today: scale, zoom, freeze |
| Menu | our own engine and table (`mod/src/menu.c`): tabs mode page / Tools / Setup, reorder, rename, add items; stock items still run the stock code behind them |
| Tools tab | crosshair, grid, status icons, values in menus, hold-DOWN freeze; opened with MODE like the rest of the menu; saved with the firmware's config at power off |


Everything above is checked on the PC on every build: `mod/audit.py` (109 screens against the layout rules), `mod/verify.py` (16 menu screens, real
firmware code), `mod/test_system.py` (display path, keys, settings, status icons), `mod/test_menu.py` (our menu, key by key),
`mod/perf.py` (cost per frame: ~0.6 M instructions).

## Code space

Main cave 0xB4B50-0xBA4A0 (22.9 KB: code, data and bss; ~300 B free) and five caves in dead
stock code (docs/dead_code.md): 0x72270 (menu.c, usbname.c), 0x71E4C (keymap.c,
crosshair.c), 0x73588 (motion.c, encstep.c), 0x75154 (uvc.c, idle.c, dashcam.c) in the
USB-host stack, 0x75C2C (memstat.c, usbfix.c, defaults.c, pcview.c) in the dashcam GPS parser, 0x48A44 (sdlog.c,
encstep.c) in unused FreeRTOS functions and 0x7AE90 (audmem.c, remote.c) in the GPS helpers. New code needs room made first (move a file, `noinline`, or put
buffers on the heap with `fw_malloc`).

## Video outputs

See docs/video_outputs.md: HDMI path (scan-out scaler, native 1280x720 case), PC camera
(quality done, 1080p plan).

## Logic still stock

See docs/own_logic.md: battery, idle, key map, remaining menu items, HDMI plug, power key.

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
* battery percentage (ADC sum at `0x16A38C+0xC`, needs a calibration from the device)

## Open issues

- [#1](https://github.com/loic-daigle/am04h-custom-firmware/issues/1) USB replug after a PC camera / SD card session freezes the device (low priority).
- [#2](https://github.com/loic-daigle/am04h-custom-firmware/issues/2) HDMI unplug back to the built-in screen: check on a TV.
- [#3](https://github.com/loic-daigle/am04h-custom-firmware/issues/3) Two unknown power-off callers.
- [#4](https://github.com/loic-daigle/am04h-custom-firmware/issues/4) 1080p PC camera (enhancement).
