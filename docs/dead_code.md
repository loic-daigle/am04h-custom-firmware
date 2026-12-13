# Dead stock code reused as a second code cave

Our code first lived only in the zero-filled cave 0xB4B50–0xBA4A0 (22.9 KB). By v32 that was
full, so we reuse stock code that can never run.

## What is reused

| Range | Size | What it was |
|---|---|---|
| **0x72270–0x731B8** (cave 2: menu.c, usbname.c) | 3912 B | USB **host** stack: `usbh_settle_new_device`, descriptor parsing |
| 0x71E4C–0x7221E (cave 3: keymap.c, crosshair.c) | 978 B | USB host: `usbh_disconnect_device` |
| 0x73588–0x73944 (cave 4: motion.c, usbfix.c) | 956 B | USB hub port enable/disable |
| 0x75154–0x75458 (cave 5: uvc.c, idle.c, dashcam.c) | 772 B | OHCI start, USB PHY over I2C |
| 0x75C2C–0x75EF8 (cave 6: memstat.c, usbfix.c, defaults.c, pcview.c) | 716 B | dashcam GPS parser (`LIGOGPSINFO`) |
| 0x7AE90–0x7B360 (cave 8: audmem.c, remote.c) | 1232 B | dashcam GPS helpers, only called from the GPS code of cave 6 |
| 0x48A44–0x48E38 (cave 7: sdlog.c, encstep.c) | 1012 B | unused FreeRTOS task-notify functions (current TCB 0x18AA14, ICSR 0xE000ED04) |

The microscope is only ever a USB *device* (Mass Storage or PC Camera, `drv_l2_usbd_*`). The
host stack comes from the dashcam SDK, where it drove a USB rear camera.

## How we know it never runs

The tools are in `tools/deadcode/` and run on the decompressed code image `main_code.bin`.

1. **`rd.py`: reachability.** It disassembles by recursive descent, starting from:
   * the reset entry;
   * every 2-byte-aligned word anywhere in the image (code and data) with the Thumb bit set that
     points into code. That covers every function pointer: task entries, callbacks, ISR tables.

   It follows fall-through, every branch and call, `cbz`/`cbnz`, and `tbb`/`tbh` jump tables, and
   marks literal pools. **No byte of these ranges is reached.**
2. **`strict.py` / `union.py`: references.** Nothing outside the four ranges refers to any address
   inside them. The checks cover:
   * any 32-bit word, at any 2-byte alignment, in code *and* data, with or without the Thumb bit;
   * any `b`/`bl`/`b<cond>`/`cbz`/`adr` target, from two linear sweeps at both alignments;
   * any `movw`/`movt` pair that builds the address.

   The ranges only call each other. They form a closed cluster with **0 external references**.
   Cave 6 (GPS) is its own cluster: `union.py 75c2c-75ef8 75fd4-76068` (the parser and its only
   caller, also unreached) reports 0 external references. A microscope has no GPS.
   Cave 8: `union.py 7ae90-7b360 75c2c-75ef8 75fd4-76068` (with the GPS parser and its caller)
   reports 0 external references and no byte reached.
   Cave 7: `union.py 48a44-48e38` reports 0 external references and no byte reached: kernel
   functions compiled in but never called or pointed to.
3. **Bytes are checked before overwriting.** `inject.py` refuses to write cave 2 unless its bytes
   match the stock SHA-1 (`66d857c5…`) or our previous injection.

## Rules for cave 2

* It holds stock bytes until we write it, so only code and constants go there: `.text2` in
  `mod/cave.ld`, currently all of `menu.c`. No `.data` and no `.bss`.
* To use the other three ranges, add them to `cave.ld` and `inject.py` the same way.
