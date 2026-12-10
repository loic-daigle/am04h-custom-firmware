#!/usr/bin/env python3
"""Rebuild the custom firmware from a dump of YOUR microscope's flash (Boya BY25Q16, 2 MB).

    python build.py original_dump.bin            -> out/FW_full.bin + out/gp_cardvr_upgrade.bin

Steps (each one checked by the tools; nothing is written outside the regions they own):
 1. boot logo      assets/boot_logo_640x480.png  -> POWER_ON_LOGO JPEG slot
 2. power-off logo tools/make_poweroff.py        -> POWER_OFF_LOGO JPEG slot
 3. theme sprites  tools/theme_openscope.py      (sub-menu box, insert-SD card, date chips ...)
 4. v7e layout     tools/build_v7e.py            (icons in the code, background, tab chip,
                                                  selection bars, Spleen 8x16 font)
 5. mod code      mod/inject.py + mod/src (SDK, menu skin at 1.5x, features; asset pack)
"""
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
T = os.path.join(HERE, "tools")


def run(*a):
    print("+", " ".join(os.path.relpath(x, HERE) if os.path.exists(str(x)) else str(x) for x in a))
    subprocess.run([sys.executable, *a], check=True, cwd=HERE)


def main():
    src = os.path.abspath(sys.argv[1])
    out = os.path.join(HERE, "out")
    work = os.path.join(out, "work")
    os.makedirs(work, exist_ok=True)
    s1, s2 = os.path.join(work, "s1_logo.bin"), os.path.join(work, "s2_poweroff.bin")
    run(os.path.join(T, "fwlogo.py"), "replace", src, "1", os.path.join(HERE, "assets", "boot_logo_640x480.png"), "-o", s1)
    po = os.path.join(work, "poweroff.png")
    run(os.path.join(T, "make_poweroff.py"), po)
    run(os.path.join(T, "fwlogo.py"), "replace", s1, "0", po, "-o", s2)
    run(os.path.join(T, "theme_openscope.py"), s2, os.path.join(work, "theme"))
    full = os.path.join(out, "FW_full.bin")
    run(os.path.join(T, "build_v7e.py"), os.path.join(work, "theme", "dump_theme.bin"), full)
    os.remove(full.replace("_full.bin", "_gp_cardvr_upgrade.bin"))
    # 5. our code: high-resolution menus at 1.5x (mod/, asset pack at flash 0x109000)
    pack = os.path.join(work, "modpack.bin")
    run(os.path.join(HERE, "mod", "assetpack.py"), pack, "1.5")
    hooks = subprocess.run([sys.executable, os.path.join(HERE, "mod", "hooks.py")], check=True,
                           capture_output=True, text=True).stdout.splitlines()[-1].split()
    v7e = os.path.join(work, "v7e_full.bin")
    shutil.move(full, v7e)
    sys.path.insert(0, os.path.join(HERE, "mod"))
    import hooks as mod_hooks
    run(os.path.join(HERE, "mod", "inject.py"), v7e, full,
        *[os.path.join(HERE, "mod", "src", s) for s in mod_hooks.SOURCES],
        *hooks, "--assets", pack, "-D", "SC_NUM=3", "-D", "SC_DEN=2")
    shutil.copy(full.replace("_full.bin", "_gp_cardvr_upgrade.bin"), os.path.join(out, "gp_cardvr_upgrade.bin"))
    print("\ndone: out/FW_full.bin (flashrom) and out/gp_cardvr_upgrade.bin (SD card root)")


if __name__ == "__main__":
    main()
