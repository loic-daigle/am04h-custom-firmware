# Logic still decided by stock code (v1.0 analysis)

All drawing is ours already (docs/stock_inventory.md). This page lists the *decisions* the stock
firmware still makes, what owning each one would give, and how safe and testable it is.
Addresses are code addresses (Thumb: +1 when called).

## Keep stock (the camera itself)

Sensor and ISP setup, preview scaler, video / photo encoding, AVI writing, file names and folders,
FAT and SD driver, USB mass storage, the UVC stack, RTC, flash config load / save, the updater.
These are large, they work, and a mistake there loses recordings or data. We only adjust them
through settings or narrow hooks (white balance, zoom, PC camera quality, settings across updates).

## Candidates

| # | Area | Stock code | What owning it gives | Risk / test |
|---|---|---|---|---|
| 1 | Battery level | `0xF4E8`, every few s | percentage, smoother level, a correct "low" | low; PC-testable logic, needs one discharge log from the device to calibrate |
| 2 | Idle: screen saver / auto off (**done**) | `0xFBF0` | one place for the rules (today: stock timers + our `hk_idle` holds) | low; PC-testable |
| 3 | Live-view keys (**done**) | per-state handlers in `KTAB` (`0x16A38C`, 7 keys × 2 handler sets) | a key map table: what MODE / OK / UP / DOWN / camera / record do, short and long | medium; PC-testable, our wrappers already run first |
| 4 | Remaining stock menu items (checked: stay stock actions) | date/time editor, language, format, default, version, playback delete / protect | everything in `setting_t`; one menu engine | medium; dialogs that erase data must keep their confirmation |
| 5 | HDMI plug / unplug | GPIO 28 (`0x10769`) → messages 0x13000000 / 0x14000000, init `0x6F98`, uninit `0x6F04` | needed for native 720p HDMI (docs/video_outputs.md) | high; TV only |
| 6 | Power key / power-off sequence | `0xF410` ("Power key OFF"), `0x1435A` | the reason is recorded (features/offlog.c, see below) | medium; device only |

## 1. Battery (`0xF4E8`)

* Samples the ADC (12 bit) and adds `value >> 4` to `KTAB+0x0C` four times, then decides on the
  sum (`+0x10` counts the samples, `+0x14` = on charger).
* Level 0–3 in `0x15C5D8+1`, with hysteresis. Sum of four samples:

  | level | main branch | second branch (`+0x14` set, likely on charger; read, not yet confirmed) |
  |---|---|---|
  | 3 | > 0x2583 (avg > 2400) | > 0x255B, or > 0x25AB from 2 |
  | 2 | 0x2448–0x2583 (2322–2400) | 0x2420–0x255B |
  | 1 | 0x22C0–0x2447 (2224–2321) | 0x2298–0x241F |
  | 0 | below | below |

* A change posts 0x7019 with the level (status icon).
* **Low battery:** one sample `>> 4` ≤ 0x842 (2114) four times in a row → "battery_low", message
  0x5006, then power off (`0x10C00` "Battery low Power off!").
* Plan: our own reader on the same samples, a moving average and a percentage from a curve
  (Li-ion: flat in the middle, so 4 levels → about 10 steps is what the ADC supports honestly).
  Calibration: one log of the averaged value from full to cut-off (the debug overlay can show it),
  then a table. The power-off threshold stays stock.

## 2. Idle (`0xFBF0`)

* `KTAB+0x98` / `+0x9A` count key-less time; the setting index (0x12358) picks the delay;
  `0x1936DC` is the idle counter we already reset. Screen saver posts 0x600B
  ("Turn off Backlight"); auto off goes through `0x13634`.
* Ours today: `hk_idle` (`0x109DC`) holds the counter while recording, playing, on HDMI, frozen,
  calibrating, and motion / remote keys reset it.
* **Done:** the stock timers stay; every rule is in `features/idle.c`: a `holds` table (recording,
  HDMI, a feature asking to stay awake) and `idle_activity()` for events (motion, remote key).
  The last rule that held the timer is in `dbg_idle_why` (1 + its index).

## 3. Keys (**done**: `features/keymap.c`)

* 7 keys, each with handlers at `KTAB+0x30+12*i` (short, long) and the press time at
  `+0x3A+12*i` (a hold is reported at 40 scan ticks, then every ~0.8 s). `0xFA50(mode)` installs
  them (mode 1 / 3: camera `0xF10D`, key 1 `0xF301`, MODE `0xF1BD`, OK `0xF249`, DOWN `0xF149`,
  UP `0xF0A5`, key 6 `0xF10D`; mode 5: only keys 1 and 2; no stock "long" handlers). They post
  the key to the current app state, which decides what it means.
* We wrap them (`sdk/system.c`, `hk_keymode`). Every key event now goes first through one table
  `{where, key, short / hold, action, arg}`; the first action that returns 1 takes the key,
  otherwise the stock handler runs. Rows today: scale (UP/DOWN/OK/MODE while measuring or
  calibrating), zoom (short UP/DOWN), freeze (hold DOWN). `as_key` sends a key as another one.
* **LED knob:** the firmware reads only ADC channels 0 and 1 (`0x278BC`: key ladder and battery).
  The knob is not read by any code, so it is most likely wired straight to the LED driver.
  Using it for zoom would need it on an ADC pin (board photos / a trace), not just firmware.

## 4. Menu items still stock (checked: keep them as stock actions)

Our menu engine (`mod/src/menu.c`) already owns every page, the order, the moves and the drawing.
The items below are opened from it (`S(id)` rows) and hand over to the stock handler `0x1B169`
(case per string id) for what happens inside. None of them is a plain value, so `setting_t` does
not fit, and redoing them would only add risk:

| Item (string id) | Stock case | Why it stays stock |
|---|---|---|
| Date / time (107) | `0x1B286` | an editor (`0x1A98D`, drawn by us) writing the RTC |
| Language (110) | `0x1B360` | get `0x1248C` (1-based byte `0x193B6C`), set `0x12470`; but the list has one entry per language in the resource pack (`0x14A1C()` − 4 = 12) and each is that language's own name (string 0 of its table): non-Latin scripts our font does not have |
| Format (113) | `0x1B2F2` | erases the card; confirmation with Cancel first |
| Default (114) | `0x1B2CA` | `0x11D48` factory values (+ ours through `hk_defaults`), confirmation |
| Version (115) | `0x1B25C` | an info page (text is ours) |
| Delete (93), Protect (94) | `0x1B3EA`, `0x1B52E` | file operations with confirmations |

If one of them ever needs a change, the hook goes on its case in `0x1B169`, not on a rewrite.

## Who powers the device off (mapped 2026-12-12)

Everything ends in the power-off routine `0x14355`. Its callers:

| Caller | What | Notes |
|---|---|---|
| `0x1777A`, `0x185C8`, `0x1BE8C` (USB loop), `0x1F558` | handlers of the power-off message 0x7006 | the message is sent from four places only: power key `0xF422`, auto power off `0xFDA6`, G-sensor timer `0x10B06`, low battery `0x10C18` |
| `0x107F8` | HDMI unplugged ("HDMI Remove") | stock behaviour |
| `0x1C6D0` | power key held, waits for release | |
| `0x12FB2` | end of a firmware update | |
| `0x1C272`, `0x1DF4E` | not identified yet | |

Unplugging in PC camera / SD card mode (**found and fixed, 2026-12-12**): the recorder showed
"power key". The peripheral task 0x10075 runs a "power line gone" check (state 0x1936E8 = 2,
counter KTAB+0xAC, ~1 s) that sends "Power key OFF" through `0xF3CC` when 0x16A698 ("a USB session
is on") is set (0x10138). The USB menu sets that flag on entry (0x1BDC4) but clears it only when
the cable comes out while the menu itself is up (0x134B2); picking a mode leaves the menu through
0x1BF10 and the flag stays set, so the shutdown stays armed even after the live view is back
(stock bug). Fix (features/idle.c): `hk_usb_end` clears it when the live view takes over after
USB (0x13518, called from the three 0x7018 handlers 0x17968 / 0x1885A / 0x1F6D0, which also
clear the USB-mode flag 0x1936E1); `hk_pwrkey_up` (0x1031A) holds the shutdown off for 10 s from
the cable coming out while USB mode is set, in case the live view is slow. (First attempt keyed
this on the menu loop, which had already ended in PC camera mode: no effect on the device.)
mod/test_power.py runs the real routine as on the device (mode picked long before, live view back
first): stock still powers off at 32 scans, fixed build never.

## Dashcam behaviours (mapped and turned off 2026-12-12, features/dashcam.c)

| Behaviour | Where | What it did | Now |
|---|---|---|---|
| Room for a new video | `0x1FB1C` from 0x20582 / 0x20A02 / 0x20B02 / 0x20B14, need = (+0x2EC + +0x2F0) MB; loop setting 0x23 | not enough free for a whole segment: delete the oldest MOVI#### (loop on) or refuse (loop off) | plain check: record if 64 MB (or the need) is free; the recorder stops itself when full. (First version forced 'off': recordings stopped after 2-3 s.) |
| Timed delete ("Step Delete") | `0x1FF78`, storage task timer (messages at 0x221DE / 0x221F6) | free space under a threshold: delete the oldest video | its free-space read (0x1FFA6) says plenty |
| HDMI unplug | `0x10769` debounced, `0x107F8` | sends 0x703C (UI back to the screen) then powers off | power-off skipped |
| Parking mode | `0x144D2` -> `0x38389(level)`, level = setting 0x0D; chip type 0x15C670 (0 none) | G-sensor armed to wake the device on a bump | level 0 (interrupts off) |
| Auto-record at power-on | `0xFE20` (power line low + wake flag 0x16E3B0) -> 0x7007 | records after a bump wake | wake flag read (0xFE32) says no |
| Reverse camera | `0x10510`: GPIO 0x45 (rear sensor), 0x44 (reverse gear) | switches the display | not polled (0x1097A) |
| Kept | low battery shutdown, auto power off (setting), G-sensor "time over" power off (only after a wake, now never) | | |

## Audio track (kept)

The microscope has no microphone, but the dashcam SDK records an audio track: encoder start
(0x936C) starts the audio task (0xE0B8), whose start allocates ~400 KB of buffers in one piece
(0x9914). Turning audio off (clearing the audio info `*0x15C530` before the encoder's preview
start) was tried on 2026-12-13 and **reverted**: the packer still declares the audio track
(params 1 / 7 / 8 / 9 at 0x91B4) and, with no audio coming, its writing stalled after 16 video
frames (MOVI0007: 0.64 s written of a 10 s recording; the next ones 0 frames). Audio stays as in
stock. If its start fails, the record log shows 76, with 20 when the buffer allocation failed.

Audio buffer length: the audio task's start (0xE2FA) sizes its buffers from encoder flag 0x80
(0x9900): clear = 32000 samples per buffer (6 x 66 KB), set = 2048 samples (6 x 6 KB), the sizes
used when audio goes to USB. A stop waits for the current buffer (up to 2 s). Forcing the short
sizes for recording made the audio task stop answering (device 2026-12-13, log 30 17 76, then a
shutdown): reverted, recording keeps the stock sizes.
