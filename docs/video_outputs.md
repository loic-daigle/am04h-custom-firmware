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
The digital zoom (`features/zoom.c`) lowers the steps and sets a centred start: at 1.875× every
screen pixel is a sensor pixel, and beyond that the picture is enlarged. Photos and videos are
encoded from the sensor separately, so they always keep the full frame.

Side effect of the stock layout: 16:9 squeezed into 1.71:1, so circles are about 4 % flat on
the panel (not on HDMI).

## HDMI

HDMI is 720p only (`0x36EF8`, "test HDMI 720p"). The 1024×600 display frame, with the camera
picture already reduced and our UI on it, goes through a second scaling engine (`0x5CAC` →
`0x2D4D4(4, 1024, 600, …)`, queue `0x169E44`, frames `0x138000` B) up to 1280×720.

* **Quality:** 1920 → 1024 → 1280, so the TV gets 1024 columns of detail, enlarged. The
  digital zoom helps here too: at 1.9×, the 1024 columns are real sensor pixels.
* **Native 720p** would mean the preview scaler writing 1280×720 frames for HDMI (bigger pool
  buffers: 1.8 MB instead of 1.2 MB each), the second engine bypassed, and every overlay (status
  icons, crosshair, scale, menus) drawn at a second frame size. That is about +25 % horizontal
  detail, for a large change in the display pipeline that can only be tested on a TV. Not done.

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
