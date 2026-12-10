# mod/ - our own code inside the stock firmware

| File | Role |
|---|---|
| `fw.h` | firmware functions / structs we call (see `docs/code_map.md`) |
| `cave.ld` | links our code into the zero cave `0xB4B50`–`0xBA4A0` |
| `inject.py` | compile C, place it in the cave, retarget `BL`/`B.W` call sites, recompress with all checks |
| `emu.py` | Cortex-M4 emulator (unicorn) with the device memory map; `System` serves flash reads from a 2 MB image, captures printf / posted frames |
| `screens.py` | runs the **real firmware menu code** (state enter + page draw) and saves the displayed frame |
| `hooks_a.py`, `menu_callsites.json` | call sites of the drawing primitives inside the menu module |
| `src/test_border.c` | test 1: frame on the canvas edges |
| `src/fullscreen_a.c` | phase A: every menu element rendered by the original code off-screen, then drawn 2.5× |

```
# build phase A on top of v7e
python mod/inject.py firmware/FW_v7e_full.bin out/A_full.bin mod/src/fullscreen_a.c $(python mod/hooks_a.py | tail -1)
# render the Video menu exactly as the firmware draws it
python mod/screens.py out/A_full.bin video.png 0x100
```

Requirements: `arm-none-eabi-gcc`, `pip install unicorn capstone pillow`.
