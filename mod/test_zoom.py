#!/usr/bin/env python3
"""test_zoom.py - digital zoom is SUSPENDED (features/zoom.c, ZOOM_SUSPENDED): re-running the
preview set-up (message 0x65000000) while the preview ran froze the device. Until a safe way is
found, UP / DOWN in the live view keep their stock actions and nothing asks for a set-up.

    python mod/test_zoom.py out/FW_full.bin"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from live import Live  # noqa: E402

fails = 0
def check(ok, what):
    global fails
    print(("ok   " if ok else "FAIL ") + what)
    fails += not ok

lv = Live(sys.argv[1])
s, syms = lv.s, lv.syms
lv.state(0x100); lv.cfg(11, 0)
n = len(s.posted)
m = lv.key(5)
check(m != [] and s.call(syms["zoom_x1000"] | 1) == 1000, f"UP in the live view: stock action, no zoom ({[hex(x) for x in m]})")
lv.show(2)
check(not any(p[0] == 0x65000000 for p in s.posted[n:]), "no preview set-up requested")
print("ALL OK" if not fails else f"{fails} FAILED")
sys.exit(1 if fails else 0)
