# AM04H custom firmware

Custom firmware for the **Annlov AM04H** 7" USB-C digital microscope (Generalplus GPCV5168B).

**[Download the latest release](https://github.com/loic-daigle/am04h-custom-firmware/releases/latest)** ·
[What changed](CHANGELOG.md) · [Install](#install) · [Back to stock](#back-to-stock) · [Contribute](CONTRIBUTING.md)

It is **our own C code running inside the stock firmware**. The stock code still does what it
does well: camera, video and photo encoding, SD card, USB and the mode switching. Our code (about
30 KB, in `mod/src/`) is compiled into free space in the firmware image and reached from about
150 call sites in the stock code. It draws every screen, runs the menu and most of the settings,
adds features and removes the dashcam leftovers the microscope inherited.

<p align="center">
  <img src="docs/screens/menu_video.png" width="32%">
  <img src="docs/screens/menu_tools.png" width="32%">
  <img src="docs/screens/menu_white_balance.png" width="32%">
</p>
<p align="center">
  <img src="docs/screens/live_recording.png" width="49%">
  <img src="docs/screens/scale_measure.png" width="49%">
</p>
<p align="center">
  <img src="docs/screens/boot.png" width="32%">
  <img src="docs/screens/scale_calibrate.png" width="32%">
  <img src="docs/screens/live_grid.png" width="32%">
</p>

*These pictures are rendered on a PC by the real firmware code with our code inside, in an
emulator (`mod/screenshots.py`). The camera picture is a test pattern.*

> ⚠️ Flashing firmware can brick a device. Keep a dump of your own flash chip
> (`firmware/stock_dump.bin` is mine) and an SPI programmer at hand.

## What it does

**Screens, all drawn by our code at the panel's native 1024×600:**
* **Menus:** tabs, cards, icons and an anti-aliased font, with each setting's current value shown
  on its row.
* **Boot and power-off screens:** show the firmware version. Stock showed a stretched JPEG.
* **Live view:** status icons, recording timer, date stamp and badges.
* **Other screens:** message cards, the USB mode screen, playback (file name, date, play / pause
  button) and the SD card update screen with a progress bar.

**Menu and settings:**
* **Our own menu engine.** `mod/src/menu.c` is a table of pages: mode page, Tools, Setup.
* **Settings run by our code.** Most settings go through our code, which calls the firmware's
  own getters and setters, so the camera sees exactly the same values.
  * Exposure, sharpness and ISO preview live while you scroll. MODE cancels and puts the old
    value back.
  * Photo sizes are labelled honestly: `16M (upscaled)` … `1920x1080 (sensor)`.
* **White balance**, which the stock menu never offered: Auto, Sunlight, Overcast, Tungsten,
  Fluorescent.
* **Our own defaults**, applied on "Default setting" and on first boot: 60 Hz, no date stamps,
  high photo quality, loop recording and parking off.
* **Settings kept across SD card updates.** The stock updater reset them on purpose.

**Digital zoom:** in the live view, UP and DOWN step through 1×, 1.9× and 2.5×. Up to 1.9× every
screen pixel is a real sensor pixel, so it is sharper and not just bigger. The scale bar follows
the zoom. Photos and videos keep the full frame.

**Recording:**
* Stopping shows "Saving…" until the file is closed, then "Saved!".
* While recording, the OK button is also checked from the display task (the key task runs late
  then), so a normal tap stops the recording.
* A second OK or remote press within 3 s of a start / stop is ignored, so a stop never turns
  into a new recording.
* The timer only shows while recording (stock showed the dashcam's 10-minute loop length).
* Video files carry their real recording date and are tagged "Digital Microscope" as artist.
  Stock wrote 2002-10-29 as the date and "Generalplus" as artist, copyright and publisher.

**Sharper PC camera:** the USB webcam stream (1280×720 MJPEG) is encoded at JPEG quality 85 instead
of the stock 50 (Tools > PC camera quality: High, Stock or Max). It shows up as "USB Microscope"
instead of "GENERAL - UVC".

**Tools tab:**
* **Crosshair** (small, large, full) **and grid** (thirds or fine), also shown on HDMI.
* **Freeze:** hold DOWN to freeze the live picture.
* **Scale bar and measuring calipers**, calibrated once with a ruler.
* **Motion keeps awake**, **PC camera quality**, **zoom on/off**, **status icons** (hi-res, stock
  or hidden) and **values in menus**. (**PC camera screen**, a live picture on the screen while the
  PC camera streams, is still experimental and off by default.)

**Dashcam leftovers removed.** The firmware comes from a car dashcam kit. These no longer
happen:
* Loop recording deleting your oldest videos to make room. A video starts if 64 MB are free.
* Powering off when the HDMI cable is unplugged. It goes back to the built-in screen.
* Parking mode, G-sensor wake-up and auto-record.
* Reverse camera polling.

**Behaviour fixes:**
* **Motion keeps it awake:** like a motion-detecting camera, the live picture is watched, and
  something moving counts as using the microscope. The screen saver and auto power off then mean
  "nothing moved and no button was pressed", and moving the board wakes a dark screen.
  Changes in lighting and exposure, sensor grain and slow light changes are ignored.
* The screen saver and auto power off no longer trigger while recording or playing a video, on
  HDMI, with a frozen picture or during calibration.
* Unplugging the cable in PC camera or SD card mode no longer powers it off a second later.
* PC camera, then unplug and replug: no more instant reset with a dark screen.
* Hold UP or DOWN in a menu to scroll; it speeds up the longer you hold.
* IR remote: its keys work like the front buttons (zoom too), keep the screen awake, and Play
  works as OK in menus.
* The live-view date/time follows the date stamp setting, and every corner item sits at the same margin.

**Setup > Version** shows our version, the stock one, the last recording events and free memory.
The card also gets `LOG.TXT`: the firmware's own log, written after recordings and at power
off. Attach it when reporting a problem; it is safe to delete.

## Compatibility

Made and tested on one microscope: an **Annlov AM04H** whose main board is marked
**DM9H-MAIN-V7** (Generalplus GPCV5168B, 2 MB SPI flash, 1024×600 screen). In theory it should
also work on other microscopes built on the same DM9H-MAIN-V7 board, since the firmware is made
for that board, but **none has been tested**. Another unit can still differ (screen, camera
sensor, stock firmware version), so on anything other than an AM04H:
* check the board name on the main board first;
* dump your own flash with an SPI programmer before updating, so you can restore it;
* know that the back-to-stock file is the stock firmware of the AM04H it was made from, not
  necessarily yours: your own dump is your real way back.

Tried it on another microscope? Please open an issue with the model, the board name and whether
it worked. See [CONTRIBUTING.md](CONTRIBUTING.md) for other ways to help.

## Known issues

* [#1](https://github.com/loic-daigle/am04h-custom-firmware/issues/1) Replugging the cable after
  an SD card / PC camera session can freeze the microscope. Power-cycle it.
* [#2](https://github.com/loic-daigle/am04h-custom-firmware/issues/2) HDMI unplug going back to
  the screen is not checked on a TV yet.
* Stopping a recording takes up to about 3 s (measured 0.4–2.8 s) while the busy camera task
  catches up; "Saving…" shows meanwhile.
* Videos keep a silent audio track: there is no microphone, but the stock video writer stops
  after a few frames without audio.
* [All open issues](https://github.com/loic-daigle/am04h-custom-firmware/issues)

## How it works

```
 stock firmware (decompressed, runs from RAM)
 ├── camera / encoders / SD / USB / state machine      ← unchanged
 ├── ~150 call sites (BL / B.W) retargeted ─────────┐
 ├── code cave 0xB4B50–0xBA4A0 (zero-filled)  ◄─────┤  our code: SDK, screens, features
 └── 7 caves in dead code (USB host, GPS…)    ◄─────┘  our code: menu engine, small features
 flash 0x109000: asset pack (icons, font, boot art), inflated on first use
```

* **Hooks** (`mod/hooks.py`). Each hook says which call site to retarget and what it must call
  today, so a mismatch stops the build. Every hook falls back to the stock code when it doesn't
  know what to do.
* **SDK** (`mod/src/sdk/`):
  * drawing with anti-aliased lines, rounded rectangles and text;
  * the asset pack;
  * key wrapping, with hold detection;
  * our settings block (`cfg_get` / `cfg_set`), saved with the firmware's own settings;
  * the idle timer.
* **Features** (`mod/src/features/`). One file each: a draw function called every frame and a key
  handler. Listed in `features.c`.
* **Screens** (`ui_menu.c`, `osd.c`, `screens.c`): the redrawn stock screens.
* **Menu** (`menu.c`): pages, rows and settings, as tables.
* **More code caves.** The stock USB-host stack, GPS parser and a few unused RTOS functions,
  left over from the dashcam SDK, can never run: no branch, pointer or address in the whole
  image reaches them. `docs/dead_code.md` has the proof
  and the tools.
* **Safety.** The SD update screen loads our font before any flash write and falls back to stock
  if it can't. The build refuses unknown bytes in either cave, forces fixed-Huffman compression
  (the boot loader can't decode anything else), and checks the CRC.

## Install

**SD card (normal way):**
1. Download `gp_cardvr_upgrade.bin` from the
   [latest release](https://github.com/loic-daigle/am04h-custom-firmware/releases/latest).
2. Copy it to the root of the microscope's SD card. Keep the name exactly `gp_cardvr_upgrade.bin`.
3. Insert the card and power on. The update screen shows a progress bar; do not power off until
   it is done.
4. Delete the file from the card afterwards: while it is there, the microscope updates again at
   every power-on.

Your settings are kept. Setup > Version shows the installed version.

### Back to stock

Every byte this firmware changes is inside the area the SD update writes, so the stock update
file undoes it exactly. Download `stock_gp_cardvr_upgrade.bin` from the release, rename it to
`gp_cardvr_upgrade.bin` and install it the same way. Afterwards, Setup > Default setting gives
you the stock factory settings.

### SPI programmer (recovery)

Only needed if the microscope no longer starts. An Arduino Uno flashed with
`arduino/frser-duino-uno-115200.hex` plus flashrom. Wire CS→D10, MOSI→D11, MISO→D12 and
SCK→D13, at 3.3 V through a level shifter, with WP and HOLD tied to 3.3 V. Dump your own chip
first (`flashrom … -r my_dump.bin`), then write the custom image (`FW_v1.0_full.bin` in the release,
`firmware/FW_full.bin` here) or your dump (stock):

```
flashrom -p serprog:dev=COM4:115200,spispeed=500k -w firmware/FW_full.bin
```

## Build and test

```
pip install -r requirements.txt                      # + arm-none-eabi-gcc
python build.py firmware/stock_dump.bin              # -> out/FW_full.bin, out/gp_cardvr_upgrade.bin,
                                                     #    out/stock_gp_cardvr_upgrade.bin
```

**GitHub Actions** (`.github/workflows/firmware.yml`) runs the same build and every check below on
each push and pull request, and attaches the firmware to the run (Actions → run → Artifacts).

Public versions start at **v1.0** (v1.1, v1.2… for updates, v2.0 for big changes); the
development builds before the first release were numbered v26–v38. To publish a release, either
push a tag:

```
git tag v1.0 && git push origin v1.0
```

or open **Actions → Firmware → Run workflow** and type the version. The version goes into the
boot screen and Version page. The release gets `gp_cardvr_upgrade.bin` (SD card),
`FW_<version>_full.bin` (SPI programmer) and `stock_gp_cardvr_upgrade.bin` (back to stock) only if every
check passed. Its text is `docs/releases/<version>.md` (default install steps when that file
does not exist), with the commit it was built from.

Every build is checked on the PC by running the real firmware code, with our hooks, in an ARM
emulator:

| Check | What it does |
|---|---|
| `mod/verify.py` | renders 16 menu screens through the real firmware drawing code |
| `mod/test_system.py` | display path, keys, settings, scale, idle timer, update hook |
| `mod/test_menu.py` | drives the real menu loop key by key: tabs, settings, previews, white balance, safety net |
| `mod/test_motion.py` | motion detector: still, grain, exposure, slow light, moving board, hand |
| `mod/test_zoom.py` | digital zoom: scaler steps / starts, centring, limits, restore |
| `mod/test_remote.py` | IR remote keys through the key map (zoom from the remote), USB menu keys and overlays; OK during a recording (seen by the display task, one toggle per tap), Saving… / Saved! |
| `mod/test_uvc.py` | PC camera JPEG quality: High / Stock / Max, buffer cap, photos unaffected |
| `mod/test_power.py` | Why it last powered off (every power-off path, kept in the settings); no power-off after unplugging in PC camera mode, through the real routine; record log, with the encoder and audio start failures; recording memory (menu icons freed, audio buffers split), mic set-up without busy-wait, SD log, video file tags |
| `mod/test_dashcam.py` | Dashcam behaviours off, through the firmware's own routines: no auto-delete of videos, no power-off on HDMI unplug, no parking mode / auto-record (`--stock` shows each one on a build without the fix) |
| `mod/test_usb.py` | USB again without restarting: the PC camera's event handler never arms the watchdog on suspend, the default handler is back after the session, the USB screen never gets frame address 0; the live picture stays on the screen in PC camera mode (start and stop messages) |
| `mod/audit.py` | 109 screens checked against the layout rules |
| `mod/screenshots.py` | the pictures in this README |

## Repository

| Path | What |
|---|---|
| `mod/src/` | our code (see [`mod/README.md`](mod/README.md) to add a feature or a menu item) |
| `mod/hooks.py`, `mod/inject.py`, `mod/make.py` | the hook list, the injector, the dev build |
| `mod/assetpack.py`, `tools/*icons.py`, `tools/boot_screen.py` | icons, font and boot art |
| `build.py` | release build from a stock dump (reproduces `firmware/FW_full.bin`) |
| `firmware/` | current build (`FW_full.bin`, `gp_cardvr_upgrade.bin`), my stock dump |
| `CHANGELOG.md`, `docs/releases/` | what changed in each version; GitHub release texts |
| `docs/STATUS.md` | where things stand and what is still stock |
| `docs/code_map.md`, `docs/stock_inventory.md` | reverse-engineering notes |
| `docs/video_outputs.md` | screen / zoom / HDMI / PC camera picture paths |
| `docs/dead_code.md`, `tools/deadcode/` | proof that the extra caves are dead code |
| `docs/legacy/bin_editing.md` | the first approach (editing the stock binary) and the firmware format |
| `arduino/`, `flash/` | SPI programmer sketch and flashrom layout |

## Hardware

| | |
|---|---|
| Board | DM9H-MAIN-V7 |
| SoC | Generalplus GPCV5168B (Cortex-M4F) |
| Flash | Boya BY25Q16BS, 2 MB SPI, 3.3 V |
| Panel | 1024×600 RGB565 |
| Sensor | 1920×1080 (photos above that are upscaled by the firmware) |
| HDMI | 1280×720 |

## License

* This project's code and docs: **GPL-3.0-or-later** (`LICENSE`): you may use, change and share
  it, and any modified version you distribute (also inside a product's firmware) must come with its
  source under the same license.
* Stock firmware © Annlov / GeneralPlus: `firmware/stock_dump.bin` is shared unmodified for owners of
  this microscope; `firmware/*.bin` builds and `re/dec/` contain or derive from it and keep their
  owners' rights. Not affiliated with Annlov.
* Fonts: [Inter](https://rsms.me/inter/) and [Nunito](https://fonts.google.com/specimen/Nunito),
  SIL Open Font License 1.1 (`assets/fonts/OFL.txt`).
* `arduino/frser-duino-uno-115200.hex`: [frser-duino](https://github.com/urjaman/frser-duino), GPL-2.0.

Details: `NOTICE.md`.

## Credits

* UI style based on [OpenScope-2C23T](https://github.com/rosenrot00/OpenScope-2C23T) (dark cards, Lucide-style icons)
