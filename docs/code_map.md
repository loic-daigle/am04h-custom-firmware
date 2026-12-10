# Main code map (reverse engineered)

All addresses are **runtime addresses**. The bootloader decompresses the GPZP code stream
(flash `0x10200`) to RAM `0x0`; Thumb functions are called at `address | 1`.

## Memory

| Range | What |
|---|---|
| `0x000000`–`0x0B4B44` | code + rodata (+ `.ARM.exidx` ending at `0xB4B44`) |
| `0x0B4B48`–`0x0BA4A4` | **zero cave, 22.8 KB** - loaded with the image, never used: our code goes here |
| `0x0BA4A4`–`0x0F8CC4` | load image of `.data` (copied at reset, then dead) |
| `0x0F8CC4`–`0x120000` | unused RAM gap (160 KB; no code references it) |
| `0x120000`–`0x15E820` | `.data` (icons, image table, menu tables) |
| `0x15E820`–`0x1EAB3C` | `.bss` |
| `0x1ECB40` | initial stack top |
| `0x1ECB44`–`0x1FFFFFF` | gp_malloc heap (32 MB RAM in total) |

Reset handler `0x493C8`: copies `.data` from `0xBA4A4`, zeroes `.bss`, calls `0x23750` (FPU on:
Cortex-M4F), then `main(0x1ECB40)` at `0x49AAC`, which sets the heap to `[arg+1, 0x1FFFFFF]`.

Flash: the app header at `0x10000` declares 0x7C8 sectors, so the bootloader reads
`0x10000`–`0x109000` as the app area. `0x109000`–`0x140000` (220 KB) is outside it and zero.

## Display

* The UI canvas is a **1024×600 RGB565 frame buffer** (stride 1024) taken from a frame pool
  (`pool_get(0x169DEC)` = `0x6C91`). Its size is `0x5C8D()` = `0x12C800`.
* Menus are drawn **1:1** into a 320×240 window at **(388, 180)**: the stock UI is small, not
  scaled.
* The finished frame is posted to the display task (`post_msg(0x1000000, canvas)` = `0x8C89`).
  The display task (`0x8D34`) shows it on layer 0, 1024×600.
* Panel driver string: `tft_RM68172_initial`.

## UI globals (`0x16A664` block)

| Address | Use |
|---|---|
| `0x16A664` u8 | base string id of the current menu table |
| `0x16A665` u8 | item count |
| `0x16A66A` u16 | title string id |
| `0x16A66C` | background frame (frozen live image) |
| `0x16A670` | **current canvas** |
| `0x16A677` u8 | "entering" flag (selection bar hidden while set) |
| `0x16A678` | saved canvas copy (restore under pop-ups) |
| `0x193B6C` | language (+1) |

## Drawing primitives

| Address | Signature | Notes |
|---|---|---|
| `0x191B5` | `blit(canvas, px, desc, mode)` | desc `{u16 w,h; u32 key; u16 x,y}`. mode 0 = fill with px[0], 1 = keyed copy, 2 = white→`0x001F`, 3 = white→`0x87BE` |
| `0x192CD` | `blit_named(name, canvas, desc, mode)` | inflates `NAME.GPZP` from the resource pack, then `blit` |
| `0x154E1` | `text(canvas, td, mode)` | td (20 bytes) `{u16 color, font, x, y, stride(0x400), clip_h(600), lang, id; u32 row0}` |
| `0x15565` | `text_raw(canvas, td2, mode)` | td2 `{u16 color, font, x, y, stride, clip_h; char *str}` (date/time) |
| `0x14B95` | `measure(td, u16 wh[2])` | width/height of a string id |
| `0x15135` | `draw_char(ch, canvas, td, mode, 0)` | advances `td->x` |
| `0x14A59` | `string_load(lang, id)` | malloc'd string |
| `0x14EB1` | `umi_resource_init()` | loads GPRS.PAK header (strings + fonts) |

## Menu module (`0x18C00`–`0x1C000`)

| Function | What |
|---|---|
| `0x19C69` | state enter: frame buffers, preloads |
| `0x19B8D` | draw a whole menu page (bar, header, rows, present) |
| `0x197C5` | header: tab chip, tab icons, title; calls footer |
| `0x19725` | footer: MODE/back, ▲▼, OK (x 397/527/547/599, y 386) |
| `0x19945` | rows: icon + text, pitch 40 |
| `0x19A7D` | selection bar |
| `0x1A209` | sub-menu box + options |
| `0x1A98D` | date/time screen |
| `0x193B5`, `0x1A4A1`, `0x1A59D`, `0x1A649` | insert-SD / "Hold on" pop-ups |
| `0x18F25` | USB menu |
| `0x1945D` | USB page (list without icons) |

## Resources

* `0x45E59` resource FS init (reads `GPNV` at flash `0x140000`, `GPAP`, pack table).
* `0x457BD(name)` open, `0x45AC5(idx, buf, len)` read, `0x458C9(flash_addr, dst)` **reads 256
  bytes from the SPI flash** (everything goes through it; the emulator replaces it).
* `0x454FD` malloc, `0x45659` free, `0x266DD` printf (UART).
