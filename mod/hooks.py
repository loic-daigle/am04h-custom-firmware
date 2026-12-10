"""All hooks of the mod firmware: the menu skin (hooks_b) + the SDK system hooks.
   python mod/hooks.py   -> prints the inject.py --hook/--expect arguments (last line)."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import hooks_b

SYSTEM = [
    (0x8278, 0x6cf8, "hk_present"),    # 0x81BC: queue the finished LCD frame for display
    (0xfb72, 0xfa50, "hk_keymode"),    # key table set up (boot)
    (0x109ce, 0xfa50, "hk_keymode"),   # key table switched (mode change)
    (0x82e4, 0x5d9c, "hk_osd"),        # 0x81BC: live-view status icons
    (0x82c2, 0x73d4, "hk_timer"),      # 0x81BC: recording timer
    (0x82d6, 0x7e38, "hk_stamp"),      # 0x81BC: date / time stamp
]

def sites():
    return sorted(hooks_b.sites() + SYSTEM)

KEEP = ["cfg_set"]   # used by tests / future features

SOURCES = ["ui_menu.c", "osd.c", "sdk/gfx.c", "sdk/assets.c", "sdk/system.c",
           "features/features.c", "features/crosshair.c", "features/keylog.c", "features/modmenu.c"]

if __name__ == "__main__":
    s = sites(); print(len(s))
    print(" ".join([f"--hook {a:#x}={h} --expect {a:#x}={o:#x}" for a, o, h in s] + [f"--keep {k}" for k in KEEP]))
