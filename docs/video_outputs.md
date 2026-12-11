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
* Encoding runs in the motion-JPEG task (`0x61xxx`–`0x65xxx`, start message `0x900000` from
  `usb_webcam_start` `0x22724`), with the JPEG engine at 1280×720.
* **1080p** would need:
  * a second frame descriptor (the probe/commit handling then has to honour it);
  * the encoder size switched by the selected frame;
  * a lower frame rate, or a higher JPEG compression. A 1080p MJPEG frame at good quality is about
    300 KB, which at 30 fps is more than the 8 MB/s endpoint. High-bandwidth isochronous
    (3 × 1024 B) is untested on this USB controller.
* **Cheaper:** the JPEG quantisation tables for the webcam stream
  (`drv_l1_jpeg_quant_*_set`). A higher quality at 720p fits the bandwidth. To be found in the
  motion-JPEG task.
