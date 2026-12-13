# Changelog

Public versions start at v1.0. The development builds before it were numbered v26–v38 and are
not listed here; `git log` has every step.

## v1.0 — first public release

Compared with the stock Annlov AM04H firmware.

### New screens
- Every screen is drawn by our code at the panel's native 1024×600: menus with tabs, cards,
  icons and an anti-aliased font; each setting's current value shown on its row.
- Boot and power-off screens at full resolution, with the firmware version (stock stretched a
  640×480 JPEG).
- Live view: hi-res status icons, recording timer, date stamp and badges, all at one margin. The
  timer only shows while recording (stock showed the dashcam's 10-minute loop length otherwise).
- Message cards, USB mode screen, playback file name and date, and the SD card update screen
  with a progress bar.
- Playback OK button with rounded play / pause icons.

### New features
- **Digital zoom:** UP / DOWN in the live view step through 1×, 1.9× and 2.5×. Up to 1.9×
  every screen pixel is a real sensor pixel. Can be turned off (Tools > UP/DOWN: zoom).
- **Crosshair** (small, large, full) and **grid** (thirds, fine), also on HDMI.
- **Freeze:** hold DOWN to freeze the live picture.
- **Scale bar and measuring calipers**, calibrated once with a ruler.
- **White balance** (Auto, Sunlight, Overcast, Tungsten, Fluorescent), which stock never offered.
- **Motion keeps it awake:** something moving under the lens counts as using the microscope,
  for the screen saver and auto power off. Lighting changes and sensor grain are ignored.
- **Sharper PC camera:** JPEG quality 85 instead of 50 (Tools > PC camera quality).
- **Recording feedback:** stopping a video shows "Saving…" until the file is closed, then
  "Saved!" for 2 s.
- **SD card log:** `RECLOG.TXT` on the card records what the firmware did around each recording
  (start, stop, failures, key presses), to help report problems. Safe to delete.
- **Setup > Version** shows the last recording events and free memory, to help report problems.

### Changed
- Settings are run by our menu engine through the firmware's own getters and setters.
  Exposure, sharpness and ISO preview live while you scroll; MODE puts the old value back.
- Photo sizes labelled honestly: `16M (upscaled)` … `1920x1080 (sensor)`.
- Our defaults on "Default setting" and first boot: 60 Hz, no date stamps, high photo quality,
  loop recording and parking off.
- Settings are kept across SD card updates (stock reset them).
- Hold UP / DOWN in a menu to scroll, faster the longer you hold.
- The PC camera shows up as "USB Microscope" instead of "GENERAL - UVC".
- Video files are tagged "Digital Microscope" as artist. Stock tagged them "Generalplus" as
  artist, copyright and publisher, with a fixed 2018-06-27 date.
- Video files carry their real recording date and time (from the microscope's clock). Stock
  wrote 2002-10-29 into every file.
- IR remote: every key works like the matching front button (zoom too), keeps the screen
  awake, and Play works as OK in menus.

### Removed (dashcam leftovers)
- Loop recording's auto-delete of the oldest videos. A video starts if 64 MB are free.
- Power-off when an HDMI cable is unplugged: it goes back to the built-in screen.
- Parking mode / G-sensor wake-up and auto-record.
- Reverse camera polling.

### Fixed
- **Recording:** videos no longer stop by themselves after 1–3 s, fail to start after a visit
  to the menus, or shut the microscope down. The menu's cached icons fragmented the memory the
  recorder needs, and the microphone set-up blocked the audio start for 5.6 s.
- **The OK button stops a recording** at the first press. While recording, the key task ran only
  every 0.6–1.7 s and most presses were never seen (the remote always worked).
- A second OK or remote press within 3 s of a start / stop is ignored, so a stop can't turn
  into a new recording.
- Unplugging the cable in PC camera or SD card mode no longer powers the microscope off ~1 s
  later.
- PC camera, then unplug and replug: no more instant reset with a dark screen.
- Buttons no longer stop working after leaving the menu.
- The screen saver and auto power off no longer trigger while recording or playing a video,
  on HDMI, with a frozen picture or during calibration.

### Known issues
- Stopping a recording takes 0.5–2 s (the camera's task is busy while recording). "Saving…"
  shows meanwhile.
- Videos keep a silent audio track. The microscope has no microphone, but the stock video
  writer stops after a few frames without audio, so it stays (about 64 KB/s).
- [#1](https://github.com/loic-daigle/am04h-custom-firmware/issues/1) Replugging the cable
  after an SD card / PC camera session can freeze the microscope. Power-cycle it.
- [#2](https://github.com/loic-daigle/am04h-custom-firmware/issues/2) HDMI unplug back to
  the screen not yet checked on a TV.
- [#3](https://github.com/loic-daigle/am04h-custom-firmware/issues/3) Two power-off paths in
  the stock code are not identified yet.
- [#4](https://github.com/loic-daigle/am04h-custom-firmware/issues/4) PC camera is 1280×720;
  1080p is planned.
- [#5](https://github.com/loic-daigle/am04h-custom-firmware/issues/5) Tools > PC camera screen
  (live picture on the screen during PC camera) does not work yet; it is off by default.
