#!/usr/bin/env python3
"""screenshots.py - the README pictures, rendered by the real firmware code with our hooks.

    python mod/screenshots.py out/FW_full.bin docs/screens

Menus are driven key by key through the real menu loop (menusim.py); the live view, scale and
status icons come from the real display path (live.py); boot / power-off from our hooks."""
import os, sys, struct
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from menusim import MenuSim  # noqa: E402
from live import Live  # noqa: E402
import screens  # noqa: E402

W, H = 1024, 600


def syms_of(path):
    return {l.split()[1]: int(l.split()[0], 16) for l in open(path + ".syms")}


def menus(path, out):
    shots = [
        ("menu_video", 0x100, ["DOWN", "DOWN"]),
        ("menu_white_balance", 0x100, ["DOWN", "DOWN", "DOWN", "OK"]),
        ("menu_photo_size", 0x101, ["DOWN", "OK"]),
        ("menu_tools", 0x100, ["DOWN", "MODE", "DOWN", "DOWN"]),
        ("menu_setup", 0x100, ["DOWN", "MODE", "MODE", "DOWN"]),
    ]
    for name, state, keys in shots:
        m = MenuSim(path, state)
        for k in keys:
            m.key(k)
        m.png(os.path.join(out, name + ".png"), (262, 124, 762, 482))
        print(name)


def live_shots(path, out):
    def shot(name, setup):
        lv = Live(path)
        setup(lv)
        Live.image(lv.show(1)).save(os.path.join(out, name + ".png"))
        print(name)
    def calibrated(lv, mode):
        lv.cfg(8, 960 & 0xff); lv.cfg(9, 960 >> 8)          # 60 px per mm
        lv.cfg(6, mode)
    shot("live_recording", lambda lv: (lv.icons(4, 6, 10, 16), lv.recording(0, 12, 34), lv.stamp(1),
                                       lv.u.mem_write(0x193b6c + 0x12, b"\x01"),          # video date stamp on
                                       lv.u.mem_write(0x1941c0, (0x100).to_bytes(2, "little"))))
    shot("live_grid", lambda lv: (lv.icons(4, 5, 16), lv.cfg(0, 2), lv.cfg(1, 1)))
    shot("scale_bar", lambda lv: (lv.icons(4, 5, 16), calibrated(lv, 0)))
    shot("scale_measure", lambda lv: (lv.icons(4, 5, 16), calibrated(lv, 2)))
    shot("scale_calibrate", lambda lv: (lv.icons(4, 5, 16), lv.s.call(lv.syms["scale_calibrate"] | 1, 2)))


def hook_screen(path, out, name, sym, msg):
    s = screens.boot(path)
    s.stub(0x8c88, lambda uc: 0)
    cv = s.canvas(0x4208)
    s.call(syms_of(path)[sym] | 1, msg, cv)
    s.canvas_png(cv, os.path.join(out, name + ".png"))
    print(name)


if __name__ == "__main__":
    path, out = sys.argv[1], sys.argv[2]
    os.makedirs(out, exist_ok=True)
    menus(path, out)
    live_shots(path, out)
    hook_screen(path, out, "boot", "hk_boot_post", 0x1000000)
    hook_screen(path, out, "power_off", "hk_off_post", 0x2000000)
