# mod/ - our own code inside the stock firmware

The stock firmware keeps running: it owns the camera, recording, files and the menus' logic.
Our C code is compiled into a zero cave of the code image and **call sites are retargeted** to it.
From there we redraw the menus at full resolution, draw on every displayed frame, see every
button press, and keep our own settings.

## Layout

| Path | Role |
|---|---|
| `src/theme.h` | **every colour and size** of our UI (menus scale, palette, overlays, mod menu) |
| `src/sdk/sdk.h` | **the SDK**: everything a feature can use (start here) |
| `src/sdk/gfx.c` | anti-aliased drawing into any 1024×600 RGB565 frame: fills, rounded rects, sub-pixel lines, any line, circles/rings |
| `src/sdk/assets.c` | asset pack (icons, font) from flash `0x109000`, shared by all tasks; text drawing |
| `src/sdk/system.c` | system hooks: frame present, key table, settings |
| `src/menu.c` | **our menu**: the tabs, their items, their order and names in one table (see "Editing the menu") |
| `src/ui_menu.c` | menu skin: stock menus redrawn at 1.5× (shapes in code, icons + font from the pack); also draws our pages |
| `src/defaults.c` | our defaults, written on top of the firmware's ("Default setting", first boot): one line per setting |
| `VERSION` | firmware version shown on the boot screen |
| `src/features/` | features: `crosshair.c` (crosshair + grid), `freeze.c` (freeze), `scale.c` (scale bar, measuring, calibration), `usbname.c` (PC Camera name), `features.c` (the list), `mod.h` (setting slots, button names, theme) |
| `src/strings.c` | **text overrides**: change any stock UI text by its id (`docs/strings_en.txt`) |
| `src/osd.c` | live-view status icons redrawn at full resolution (replaces `0x5D9C`) |
| `hooks.py` | every hooked call site + the source list |
| `make.py` | asset pack + compile + inject on top of a base image (scale read from `theme.h`) |
| `preview.py` | **see every screen on the PC**: builds, then renders menus + live view + mod menu into `preview/index.html` |
| `audit.py` | **renders every screen** (all menu rows, sub-menus, date fields, pop-ups, USB, live states, mod menu) and checks the layout rules (inside the screen, no overlaps, centred on pills, margins) → `audit/index.html` |
| `perf.py` | per-frame cost of our code (instructions, by function) |
| `live.py` | runs the real live-view display path in the emulator (fake camera image, keys, settings) |
| `inject.py` | compile, place in the cave, retarget `BL`/`B.W` call sites, recompress, all checks; writes `<out>.syms` |
| `assetpack.py` | builds the asset pack (icons from `tools/menu_icons.py`, font) at a given scale |
| `emu.py` | Cortex-M4 emulator (unicorn) with the device memory map |
| `screens.py`, `verify.py` | run the **real firmware menu code** and render 13 screens (regression) |
| `menusim.py`, `test_menu.py` | drive the **real menu state key by key** (OK / UP / DOWN / MODE like `0x1BFBD`) and test our menu: tabs, Tools items, stock items applied by the firmware, leaving, hold-UP |
| `test_system.py` | run the **real display path and key handlers** with our hooks: overlays, key wrapping, mod menu, settings |

## How it hooks in

| Hook | Site | What we get |
|---|---|---|
| `hk_present` | `0x8278` in `0x81BC` (`bl 0x6CF8` = queue frame for the LCD) | every LCD frame (camera + stock OSD, menus, playback) right before it is shown |
| `hk_keymode` | `0xFB72`, `0x109CE` (callers of `0xFA50`) | the key table at `0x16A38C` just rewritten: we wrap its handlers |
| menu skin | 69 call sites of blit / text / measure in `0x18C00`–`0x1C000` | the stock menus' drawing |

* **State**: `FW_STATE` (`0x1941C0`): `0x100` video, `0x101` photo, `0x102` playback, `0x103` menu.
* **Keys**: 7 ADC keys. A handler gets the hold time: a press is reported on release (time < 40),
  a hold is reported once at 40 scan ticks (no release event after it). What a key does is in
  one table, `src/features/keymap.c` (`{where, key, short / hold, action, arg}`): an action
  returns 1 to take the key, 0 to let the next row or the stock handler have it.
* **Settings**: 48 bytes (`cfg_get` / `cfg_set`), stored at `0x193B6C+0x180` in the firmware's own
  512-byte config sector, which it saves at power off when dirty. Our block has its own magic and
  checksum; 0 is every setting's default.
* **Threads**: frame callbacks run in the display task, key callbacks in the peripheral task, the
  menu skin in the UI task. Key callbacks only set flags; drawing happens in frame callbacks.
  No floating point (unknown whether the RTOS saves FPU registers).

## Editing the menu

Firmware settings are rows `F(string id, icon, setting)`; each `setting_t` gives the firmware's
getter/setter, its option strings, an optional hardware call and live preview, and optional
English labels. Stock-only items (`S(...)`) still run the firmware's own handler.


`src/menu.c` holds the whole menu as a table. Each visit shows the page of the mode it was opened
from (Video / Photo / Playback), then **Tools**, then **Setup**; MODE steps through them and leaves
after the last one (hold MODE also leaves).

```c
static const item_t video[] = { S(5, 0x155d2c), S(6, 0x154d2c), S(7, 0x153d2c) };   /* stock items */
static const item_t tools[] = {
    M(CFG_CROSS, 0x544C0000, "Crosshair", v_cross),     /* our item: setting slot, icon, name, values */
    ...
};
```

* **reorder / move**: move a line (a stock item works on any page: its id carries it)
* **hide**: delete the line;  **rename**: a stock item's text is in `strings.c` (by id)
* **new setting**: a slot in `features/mod.h`, its values array, one `M(...)` line, an icon
  in `tools/menu_icons.py` (+ its key in `assetpack.py`)
* stock items keep the stock code for everything behind them (option lists, date editor,
  format, delete...): `S(id, icon)` with the string id from `docs/strings_en.txt`

How it works: we take over the page level (drawing: all calls of `0x19B8D` / `0x19A7D`; keys:
`0x1B9E5` OK, `0x1BBE9` UP/DOWN, `0x1A0E1` MODE at their call sites in `0x1BFBD`). Opening a
stock item sets the stock page base to its id and hands it to `0x1B9E5`; the stock flow comes
back to the page through `0x19B8D`. With the Tools tab off (`MENU_TOOLS 0`) the menu gives the
same frames as the stock one, key for key (checked with `menusim.py` against v27).

## Adding a feature

```c
#include "mod.h"
static void frame(uint16_t *fb, int state) {            /* draw on the frame about to be shown */
    if (state != ST_VIDEO && state != ST_PHOTO) return;
    g_circle16(fb, 512 * 16 + 8, 300 * 16 + 8, 100 * 16, 24, C_WHITE, 12);
}
static int key(int k, int ev, int dur) { return 0; }     /* 1 = swallow */
const feature_t feat_ring = { "ring", 0, frame, key };
```

Add it to `features.c` and its file to `SOURCES` in `hooks.py`, then:

```
python mod/preview.py                            # ~10 s: build + render every screen -> preview/index.html
python build.py firmware/stock_dump.bin          # -> out/gp_cardvr_upgrade.bin (SD) and out/FW_full.bin
python mod/verify.py out/FW_full.bin menus.png   # stock menus still render (13 screens, 0 errors)
python mod/test_system.py out/FW_full.bin sys.png
```

Space: the cave is 22.8 KB (≈6.4 KB used). If it ever runs out, the unused RAM gap
`0xF8CC4`–`0x120000` (160 KB) can hold more code loaded from the asset pack area at boot.

Requirements: `arm-none-eabi-gcc`, `pip install unicorn capstone pillow`.
