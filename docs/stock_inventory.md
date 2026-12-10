# What the stock code still draws

Written for v25. In v26, items 1-5 of "Still stock and reachable" are ours (hooks: 0x1615E, stamp mode 3, 0x18FD0, 5 new OSD icons, 0x12AE6..0x13020 + 0x12C9A/0x12CBA); item 8 was wrong, see below.

**HDMI correction (v27).** 0x7D0D and the HDMI copies of the drawing functions (0x5E78 slots,
0x60A0 badges, 0x7464 timer, 0x7BA4 stamp) are never called: nothing points at 0x7D0D.

* With HDMI plugged in, [0x169D48]=3 and live frames still go through 0x81BC. 0x81BC copies
  0x130000 bytes (1024x608) instead of 0x12C800. All our OSD hooks run there, with the same 1024 stride.
* The message box uses the HDMI branch of 0x60F4 (0x6038 at 0x65E2), which is already `hk_msgbox`.
* There were only two HDMI-only differences:
  * the playback file name (now drawn on both outputs);
  * the blue panel of the playback "No File"/"No Card" screen (0x167C5). The frame is now cleared at the tail post 0x168F8. Addresses are RAM (code) addresses.

## How frames reach the screen

Every frame is shown through the display task (0x8D35). Its messages call 0x81BC(buffer, type):

| type | message(s) | what it is | OSD drawn? |
|---|---|---|---|
| 0 | 0x06000000 | live camera frame | yes |
| 1 | 0x01000000, 0x0A000000 | UI canvas (menus, upgrade, startup, thumbnails) | yes |
| 2 | 0x02000000, 0x0B000000 | decoded playback frame (photo, video, logos) | yes |
| 3 | 0x09000000 | HDMI frame (0x7D0D) | HDMI OSD |
| 4 | 0x62000000 | "plain" frame (USB page, USB mode screen): no OSD | no |
| 5 | 0x07000000 | lane-guide calibration (dashcam) | — |
| 6 | — | rear-camera PIP (dashcam) | — |

All types end in 0x6CF8 at 0x8278, so `hk_present` already sees every LCD frame, the upgrade included.
The OSD is drawn only when [0x169D48+0x82] == 0xFF. [0x169D48] is the output: 1 LCD, 3 HDMI.

App states (0x1941C0, dispatcher 0x1573D):

| value | state |
|---|---|
| 0x100 | video (0x1ED89) |
| 0x101 | photo (0x184C9) |
| 0x102/0x106 | playback (0x17349) |
| 0x103 | menu (0x1BFBD) |
| 0x104 | startup (0x1C815) |
| 0x105 | thumbnails (0x1DE29) |

## Still stock and reachable

| # | What | Where it is drawn | Notes |
|---|---|---|---|
| 1 | **Playback file name**, top left (e.g. `PICT0007.JPG`) | 0x16119(1, frame): text2 at 0x1615E, pos (130,10) LCD / (180,20) HDMI, string = [0x194228] (copy of the file entry at 0x194218, +0x10 = name) | drawn into the decoded frame itself, after every decode (0x16911) and redraw (0x166D1) |
| 2 | **Playback file date/time**, bottom right, two lines | 0x7E38 → 0x7874 (date stamp mode 3, at 944,520), glyphs 0x5928; time = 0x16A5E0 (sec,min,hour,day,month,year) filled by 0x15CA4 from the FAT entry; date order = cfg +0x35 | mode 3 is set only by playback (0x73C0(1,3)); `hk_stamp` falls back to stock for it |
| 3 | **USB mode screen** after choosing Mass Storage / PC Camera | 0x18F25: whole frame filled with 0x1F1F (blue), centred text id 138/139 at 0x18FD0, posted as type 4 | the text is already ours (`hk_text`); the blue fill is stock. Charging mode (140) shows nothing |
| 4 | **Status icons not redrawn**: Burst (slot 50, cfg +0x14, photo mode), hand (49, cfg +0x2F, no menu item → factory default), loop (9) and moon (13) in video state, parking car (77, cfg +0x0C, forced 0 by 0x11D48) | 0x5D9C slots, drawn by `stock_slot` in osd.c (old 32-px image, unscaled) | Burst is the only one surely reachable; the others depend on config or rare states |
| 5 | **Firmware upgrade screens** | 0x129E1: black 1024x600 canvas, white stock text at (10,100/120/140): "Upgrading firmware...", "Do not power off now", "00%"; progress = 2 digits from the number font (0x15135, at 0x12C9A/0x12CBA) over a 22-px black box; end: "Remove SD card and / restart now / 100%" or "Upgrade fail" | see "Upgrade safety" |
| 6 | **Boot and power-off logos** | JPEG resources decoded full screen (0x1C5E9 POWER_ON_LOGO, 0x14355 POWER_OFF_LOGO, shown 1 s) | already custom images; they pass through `hk_present`, so code could draw over them too |
| 7 | **Menu background when entering from playback** | 0x19EE1: the current file decoded as the backdrop (photo 0x13669, video first frame 0x137C1/0x138DD, audio file → AUDIO_REC_BG.JPG) | content, not UI: nothing to restyle |
| 8 | **HDMI output** (whole OSD) | 0x7D0D: slots 0x5E78 (table 0x120574), badges 0x60A0, message box 0x6038 at 0x7DE2, timer 0x7464, stamp 0x7BA4 at (808,450) | same 1024x600 frame size as the LCD. Hot-plug = GPIO 28 (0x10769) → 0x13000000/0x14000000. Only matters if this unit has an HDMI port |

## Already ours (checked in this pass)

* Message cards (0x13064/0x13130 → v25), including "No File", "No Card", "Hold on", "Protected!", "SDC Error", battery low at startup/power-off.
* The playback resolution badge (0x15D41 → 0x132C0) and the playback speed badge.
* The playback elapsed time: 0x5AF8 turns the decoder position into [0x169D48+0xC..0xE], and `hk_timer` draws it.
* The lock icon in playback (slot 42/43).
* The USB page, all menu pages, sub-menus, date editor.

## Dead code (no path reaches it on this firmware)

| What | Why it is dead |
|---|---|
| Thumbnail grid (0x1D54D, 0x1CA6D, frame 0x1CFB0) | Entered only on message 0x7020 in playback ([0x16A5B9] set), and no key handler or state sends 0x7020. It also lays out a 3x3 grid of 96x64 thumbnails inside a 320x240 corner of the 1024x600 canvas: old dashcam code that was never adapted |
| GPS speed "0.0 km/h" (0x5AA4) | Runs only if [0x16A358]==1, and nothing writes that byte |
| Lane-guide lines (0x8090, frame type 5) | Rear-camera "BACK A CAR" feature; no 0x07000000 sender |
| Rear-camera PIP (type 6, 0x5BFC) | Same rear-camera feature |
| 0x60F4 digit counters (flags +0x29/+0x2A, values 0x18E8F8..) | Setters 0x6C50/0x6C6C are never called |
| 0x60F4 grow transition (modes 1/2, +0x80 doubling) | Setters 0x6C44/0x6AE0 are never called |
| Audio player screen (AUDIO_REC_BG.JPG, slots 33–40 volume/WAV controls, 0x10C9D..0x117B9) | Only for .WAV files; the microscope does not record audio. Reachable only if someone copies a WAV to the card |

## Upgrade safety (for item 5)

* The upgrade runs from the startup state (0x1C89E → 0x129E0), before the live view.
* Our code (in RAM) already runs on every upgrade frame through `hk_present`/OSD hooks. All upgrades since v15 went through it without trouble.
* The real risk is a **first** use of the asset pack (flash 0x109000) while the upgrade is rewriting that area. `asset()` inflates the pack lazily from flash.
* A custom upgrade screen must therefore force the pack to load on the first frame, the "00%" frame, which is posted before any erase. Or it must draw with vectors only.
* After writing, the firmware re-reads its own resources (0x14EB1) before the final text. Our RAM copy of the pack stays the old one, which is fine for the last frame.
* Progress digits use the stock number font cache (RAM). Our replacement would hook 0x15135 at 0x12C9A/0x12CBA and text2 at the six 0x12xxx sites.
