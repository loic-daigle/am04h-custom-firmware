# Before our own code: editing the stock binary (v1 – v7e)

The first versions changed the stock firmware's own images, icons and font in place
(`tools/build_v*.py`). Our C code (see the main README) replaced that approach; these notes are
kept because the format knowledge is still what the build relies on.

![v7e menus](ui_preview.png)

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

Measured with a calibration build (`tools/calib.py`, no longer shipped) and `tools/rectify.py` + `tools/gridfit.py`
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
| `gpfont.py` | Bitmap font decode/encode (the Spleen 8×16 import of these versions was removed) |
| `theme_openscope.py` | Dark theme sprites |
| `menu_icons.py`, `osd_icons.py`, `build_v4.py` | Icons into the code + safe recompression |
| `build_v7*.py` | Measured layout (v7 → v7e) |
| `calib.py`, `rectify.py`, `gridfit.py`, `zoomlab.py` | Calibration firmware and photo measuring |
| `variants.py`, `make_poweroff.py` | Boot / power-off logo rendering |

