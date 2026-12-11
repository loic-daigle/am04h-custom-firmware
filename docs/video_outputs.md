# Picture paths: screen, digital zoom, HDMI, PC camera (analysis, v1.0)

## Screen (and what the digital zoom changes)

Sensor 1920×1080 (or 1280×720 in 720p video) → **preview scaler** (channel 0, registers
`0xD1300000`, set up by `0x88C1`) → 1024×600 display frames → panel.

| Register | Meaning |
|---|---|
| +0x08 / +0x0C | output width − 1 / height − 1 |
| +0x10 / +0x14 | x / y step, 16.16 source pixels per output pixel |
| +0x18 / +0x1C | x / y start, 16.16 |
| +0x20 / +0x24 | input width − 1 / height − 1 |

At 1× the step is 1.875 horizontally, so 47 % of the sensor's columns are never shown.
The preview job (1024x600, channel 0) is set up by the display task in `0x88C1` on message
`0x65000000` (reset `0x54A20`, input size, steps `0x54ABD`, starts, addresses); every frame only the
addresses change and the job restarts. Steps written into the running job are ignored (device test),
so the digital zoom (`features/zoom.c`) changes the steps and starts inside that set-up and posts
`0x65000000` again on a level change: at 1.875× every
screen pixel is a sensor pixel, and beyond that the picture is enlarged. Photos and videos are
encoded from the sensor separately, so they always keep the full frame.

Side effect of the stock layout: 16:9 squeezed into 1.71:1, so circles are about 4 % flat on
the panel (not on HDMI).

## HDMI

HDMI timing is always 720p (`0x36EF8`, "test HDMI 720p"). Display type `*0x169D48`: 1 panel,
3 HDMI (`0x5D00` returns it).

Path today (HDMI init `0x6F98`):
1. The display task sets up the preview at **1024×600** whether the output is the panel or HDMI
   (`0x88D8`, `0x8EDA`, `0x9092`: width / height 0x400 / 0x258 forced for type 1 and 3), and our
   UI and the stock UI draw on those frames (`FB_W` / `FB_H` in `sdk.h`).
2. `0x71B4` takes each finished 1024×600 frame (queue `0x169E44`) and copies it with the 2D engine
   at `0xC0240000` (`0x5CAC` → `0x2D4D4(4, 1024, 600, src)`: +0 source, +4 destination,
   +8 / +0xC size, +0x10 mode, +0x14 start) into an HDMI frame (pool of 5 × 0x138400 B,
   0x619400 B allocated, `0x169D48`+0xA4).
3. The scan-out controller (`0xD0500000`) reads that 1024×600 frame and **scales it to 1280×720
   itself**: `0x36FC8(6, 0)` → `0x36C80(5, 1024, 600)` (source size, `0xD050036C`) and
   `0x2C180(1024, 600, 0)` → `0x2B7E0`: 16.16 ratios in `0xD05002F8`, enable `0xD05002FC`.

The stock code already has a **native 1280×720 case** in the same function (`0x37044`, display
type 5): `0x36C80(5, 1280, 720)` and `0x2C190` (scaler off), with HDMI audio set up.

**Native 720p** therefore needs, in HDMI mode only:
* the preview at 1280×720 (the three places in step 1) and display frames of 0x1C2000 B
  (`0x5C8C` returns 0x130000 for HDMI today);
* the HDMI frame pool at 5 × 0x1C2000 B (about +3 MB) and the copy in step 2 at 1280×720;
* the scan-out set up like the type-5 case (source 1280×720, scaler off);
* every drawing (stock UI images, our OSD, menus, scale bar, crosshair, zoom, motion) on a
  1280×720 frame: `FB_W` / `FB_H` become variables, and positions scale from 1024×600.

Gain: about +25 % horizontal and +20 % vertical detail on the TV, and round circles.
Risk: RAM (the free heap with the bigger pools is unknown until measured on the device) and a
change in every drawing path; it can only be checked on a TV. A setting (default Off) keeps the
stock path available: with a black TV, unplugging HDMI brings the panel back to turn it off.

## PC camera (UVC)

* Descriptors (data image, RAM `0x15C894`): MJPEG only, **one frame size, 1280×720 at
  30 fps**. Isochronous endpoint 1 × 1024 B per microframe = about 8 MB/s.
* Encoding: the UVC task (`0x228EC`, messages 1 start / 2 stop / 3 frame done) posts
  `0x900000` (`MSG_AVI_START_ENCODE`) from `0x2268C` and `0xA00000` from `0x2272C` to the video
  encoder task: the same path as recording.
* Encoder parameters are set at `0xA680` in the context `0x18AF28`: width / height (+0x58 / +0x5C),
  JPEG quality (+0x60 / +0x64), frame buffers (count +0x34, size +0x38). Two modes: quality 50 with
  0x96000 B (600 KB) buffers, or quality 75 with 0x57800 B (350 KB). The quality goes through
  `0x6AF5C(table, quality, header)` (IJG scaling of the standard tables; 50 = the standard tables
  as they are); for MJPEG the header is written by `0x6160C`.
* **Done (v1.0): higher quality.** `features/uvc.c` hooks the 12 calls of `0x6AF5C` and, while the PC
  camera streams (between the start and stop above), uses quality 85 (Tools > PC camera quality:
  High), the firmware's (Stock) or 95 (Max). The cap is 85 with the 350 KB buffers, so a busy frame
  stays inside its buffer. Setup > Version shows the last session: size, stock and used quality,
  buffer size. Checked by `mod/test_uvc.py` through the firmware's own header setup.
* **1080p** would need:
  * a second frame descriptor (the probe/commit handling then has to honour it);
  * the encoder size switched by the selected frame (+0x58 / +0x5C come from the stream
    description at `*0x15C52C`, offsets +0x1A / +0x1C);
  * a lower frame rate (15-20 fps), since a good 1080p MJPEG frame is about 300-400 KB and the
    endpoint carries about 8 MB/s; a frame buffer above 600 KB.
