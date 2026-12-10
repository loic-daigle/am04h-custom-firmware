#!/usr/bin/env python3
"""preview.py - see every screen of a build on the PC, rendered by the REAL firmware code in the
emulator with our hooks: stock menus (skinned), live view with overlays, status icons, mod menu.

    python mod/preview.py                 # build from firmware/FW_v7e_full.bin, then render
    python mod/preview.py out/FW_full.bin # render an existing build
Writes preview/index.html + one PNG per screen (open index.html in a browser)."""
import os, subprocess, sys
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
from live import Live  # noqa: E402
import verify  # noqa: E402

CFG_CROSS, CFG_GRID, CFG_KEYHUD, CFG_OSD = 0, 1, 2, 3


def main():
    out = os.path.join(ROOT, "preview")
    os.makedirs(out, exist_ok=True)
    if len(sys.argv) > 1:
        fw = sys.argv[1]
    else:
        fw = os.path.join(out, "FW_full.bin")
        subprocess.run([sys.executable, os.path.join(HERE, "make.py"),
                        os.path.join(ROOT, "firmware", "FW_v7e_full.bin"), fw, "-q"], check=True)
    shots = []

    def live(name, setup, frames=1):
        lv = Live(fw)
        lv.cfg(CFG_KEYHUD, 1)
        setup(lv)
        p = os.path.join(out, name.replace(" ", "_").lower() + ".png")
        Live.image(lv.show(frames)).save(p)
        shots.append((name, p))

    live("Live view", lambda lv: lv.icons(4, 5, 16))
    live("Live recording", lambda lv: (lv.icons(4, 6, 10, 16), lv.recording(0, 12, 34), lv.stamp(1)))
    live("Stock status icons", lambda lv: (lv.icons(4, 6, 10, 16), lv.recording(0, 12, 34), lv.stamp(1), lv.cfg(CFG_OSD, 1)))
    live("Crosshair large + thirds", lambda lv: (lv.icons(4, 5, 16), lv.cfg(CFG_CROSS, 2), lv.cfg(CFG_GRID, 1)))
    live("Fine grid", lambda lv: (lv.icons(2, 5, 17), lv.cfg(CFG_CROSS, 3), lv.cfg(CFG_GRID, 2)))
    live("Mod menu", lambda lv: (lv.icons(4, 5, 16), lv.key(5, 40)))
    live("Key display", lambda lv: (lv.cfg(CFG_KEYHUD, 0), lv.icons(4, 5, 16), lv.key(3, 3)))

    rows, errors = verify.run_all(fw)
    for name, im, _note in rows:
        p = os.path.join(out, "menu_" + name.replace(" ", "_").replace("/", "_").lower() + ".png")
        im.save(p)
        shots.append(("Menu: " + name, p))

    with open(os.path.join(out, "index.html"), "w") as f:
        f.write("<!doctype html><meta charset=utf-8><title>AM04H preview</title>"
                "<style>body{background:#111;color:#ddd;font:14px system-ui;margin:24px}"
                "figure{display:inline-block;margin:0 16px 24px 0}img{width:512px;border:1px solid #333}"
                "</style><h1>AM04H mod preview</h1>")
        for name, p in shots:
            f.write(f"<figure><img src='{os.path.basename(p)}'><figcaption>{name}</figcaption></figure>")
    print(f"{len(shots)} screens -> {out}/index.html" + (f"  ({errors} emulation errors)" if errors else ""))


if __name__ == "__main__":
    main()
