# AM04H custom firmware

Custom firmware for the **Annlov AM04H** 7" USB-C digital microscope. The stock firmware keeps doing
the work (camera, recording, files, USB, menu logic); our own C code, injected into it, redraws the
whole UI at the panel's full resolution and adds features:

* menus at 1.5× with anti-aliased shapes, icons and font, and each setting's current value
* live view: hi-res status icons, recording timer and date stamp; crosshair and grid overlays
* our own **Tools** tab in the menu (MODE), settings kept across power off
* our own boot and power-off screens (with the firmware version) and our own defaults
* scale bar and measuring calipers, calibrated with a ruler (Tools)
* freeze the live picture (hold DOWN)
* an SDK, a theme file, text overrides and a PC preview of every screen, so changes are easy

See [`mod/README.md`](mod/README.md) for the code and [`docs/STATUS.md`](docs/STATUS.md) for where things stand.

![UI preview](docs/ui_preview.png)

> ⚠️ Flashing firmware can brick the device. Always keep a dump of your own flash chip
> (`firmware/stock_dump.bin` is the dump of mine) and an SPI programmer at hand.

## Hardware

| | |
|---|---|
| Board | DM9H-MAIN-V7 |
| SoC | Generalplus GPCV5168B |
| Flash | Boya BY25Q16BSTIG, 2 MB SPI, 3.3 V |
| Panel | 1024×600 RGB565 (stock UI drawn 1:1 at 320×240; ours uses the full panel) |

## Files

| Path | What |
|---|---|
| `firmware/FW_v32_full.bin` | **v32**: current build (our code, see `mod/`). Full 2 MB image, for flashrom |
| `firmware/FW_v7e_full.bin` | v7e: stock-size menus (graphics only) |
| `firmware/gp_cardvr_upgrade.bin` | Same firmware for the SD-card updater (first 0x1A7000 bytes) |
| `firmware/stock_dump.bin` | Original flash dump (restore) |
| `firmware/CALIB_full.bin` | Calibration build: grid background and coloured sprites, used to measure the layout |
| `build.py` | Rebuilds `FW_full.bin` from a stock dump (reproduces `FW_v32_full.bin` byte for byte) |
| `tools/` | Firmware tools (see below) |
| `flash/layout.txt` | flashrom layout with one region per resource |
| `arduino/` | Arduino Uno SPI programmer: serprog sketch, frser-duino hex, status-register clearer |

## Build

```
pip install pillow numpy scipy
python build.py firmware/stock_dump.bin     # -> out/FW_full.bin, out/gp_cardvr_upgrade.bin
```

## Flash

**SD card:** copy `gp_cardvr_upgrade.bin` to the root of a FAT32 card, insert, power on.
(The SD updater stopped accepting updates on my unit after a brick, so I flash with an Arduino.)

**Arduino Uno + flashrom** (Uno flashed with `arduino/frser-duino-uno-115200.hex`, chip wired to
D10 CS, D11 MOSI, D12 MISO, D13 SCK, 3.3 V through a level shifter, WP and HOLD to 3.3 V):

```
flashrom -p serprog:dev=COM4:115200,spispeed=500k -l flash/layout.txt ^
  -i code -i bg -i bars -i insertsd -i daybar -i font -i offlogo -i logo --noverify-all -w firmware/FW_v7e_full.bin
```

Only include the regions that changed: writing the whole chip at 115200 baud is slow.

## Firmware format (what the tools know)

Flash map of the 2 MB chip:

| Offset | Content |
|---|---|
| `0x000000` | Boot header `PGpssiipps` + first stage |
| `0x010200` | Main code, **GPZP**-compressed (ends ≤ `0x7D000`) |
| `0x140000` | `GP DV BootLoader v2.2` |
| `0x154000` | **GPRSPAK** resource pack (sprites, JPEG logos, WAVs, `GPRS.pak`) |
| `0x157800` | `GPRS.pak`: strings for every language + bitmap fonts |
| `0x1B9000` | Settings |

* **GPZP** = `"GPZP"` + raw deflate + CRC32 + length. The decompressor only supports
  **fixed-Huffman** blocks: a dynamic-Huffman stream bricks the device (no boot, no LED).
  `gpres.gpzp_compress` forces `Z_FIXED` and checks every block.
* **Sprites** are raw RGB565 LE. `0x8C71` is the transparent colour (stock uses it in
  `BACKGROUND`, `TOPBAR`, `SELECTBAR_LONG`). Each sprite must fit its original slot.
* **Icons** are 32×32 RGB565 blocks inside the decompressed code. Menu/tab/footer icons may
  only use white `0xFFFF`, black `0x0000` and `0x8C71`. On the selected row the firmware turns
  the **white** pixels blue.
* **UI font** (English): `GPRS.pak + 0x164C6`, 96 glyphs (ASCII 32–127). Each table entry is
  `<w, h, bytes_per_row, 0, u32 offset>`, followed by 1-bit rows, MSB first. Stock is 11×19 with
  2 bytes/row. The firmware uses `w` as the advance width (9 gives the tight Spleen spacing).
  `gpfont.py` decodes and re-encodes it byte-identically.
* A table at code `0xBA514` lists UI images as `<w, h, key, x, y>`. Many positions are
  overridden at run time, so the layout was **measured on the device** instead (below).

## Measured layout (320×240)

Measured with `firmware/CALIB_full.bin` and `tools/rectify.py` + `tools/gridfit.py`
(photo straightened on the yellow border, then corrected on the 10 px grid, error < 0.5 px).

| Element | Position |
|---|---|
| Panel (stock transparent border) | x 6–313, y 6–233 |
| Tab chip `TOPBAR` 48×32 | x 12 (video) / 62 (setup), y 10 |
| Tab icons | video ≈ (21, 11), setup ≈ (72, 11) |
| Title text | right-aligned, last cell ends at x 308, cell top y 25 |
| Selected row `SELECTBAR_LONG` 296×40 | (13, 51 + 40·i) |
| Row icon | (19, 54 + 40·i); row text cell (55, 60 + 40·i) |
| Sub-menu `SELECTBOX_SUB` 256×160 | (56, 46) |
| Sub-menu selection `SELECTBAR_MIDD` 216×32 | (76, 51 + 39·i), text centred on x 184 |
| Footer icons | y ≈ 207; page number cell top 212, right edge ≈ 303 |

`tools/preview_measured.py fw.bin out.png` renders the menus from a firmware image with these
positions, the firmware's own font, icons and sprites (validated against the calibration photo).

## Tools

| Tool | Purpose |
|---|---|
| `gpres.py` | GPRSPAK list/export, GPZP (de)compress, sprite replace with slot/CRC checks |
| `deflate_inspect.py` | Deflate block parser (checks fixed-Huffman only) |
| `fwanalyze.py` | Dump analyser (map, strings, extracted resources) |
| `fwlogo.py` | Replace a boot/power-off JPEG in place (same slot, 0xFF padding) |
| `gpfont.py`, `build_font.py` | Bitmap font decode/encode, Spleen 8×16 import |
| `theme_openscope.py` | Dark theme sprites |
| `menu_icons.py`, `osd_icons.py`, `build_v4.py` | Icons into the code + safe recompression |
| `build_v7*.py` | Measured layout (v7 → v7e) |
| `calib.py`, `rectify.py`, `gridfit.py`, `zoomlab.py` | Calibration firmware and photo measuring |
| `variants.py`, `make_poweroff.py` | Boot / power-off logo rendering |

## Fonts and credits

* [Spleen](https://github.com/fcambus/spleen) by Frederic Cambus, BSD-2-Clause (`assets/fonts/LICENSE-spleen`)
* [Nunito](https://fonts.google.com/specimen/Nunito) and [Inter](https://rsms.me/inter/), SIL Open Font License 1.1
* UI style based on OpenScope-2C23T (dark cards, Lucide-style icons)
* Stock firmware © Annlov / Generalplus. `firmware/*.bin` contain their code.
