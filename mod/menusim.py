#!/usr/bin/env python3
"""menusim.py - drive the real menu state (0x103) in the emulator, key by key, like 0x1BFBD does.

    m = MenuSim("out/FW_full.bin", 0x100)     # opened from video
    m.key("DOWN"); m.key("OK"); m.png("x.png")

The keys go through the call sites in 0x1BFBD (OK 0x1C356, UP/DOWN 0x1C1E4, MODE 0x1C1AA), so a
stock image runs the stock handlers and ours runs menu.c. Each key returns the frame shown."""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import screens  # noqa: E402
from live import bl_target  # noqa: E402

MSG = {"OK": 0x7001, "DOWN": 0x7002, "UP": 0x7004, "MODE": 0x7008}


class MenuSim:
    def __init__(self, path, prev=0x100, pre=None):
        self.s = s = screens.boot(path)
        u = self.u = s.u
        code = bytes(u.mem_read(0, 0xBA4A4))
        self.f_enter = bl_target(code, 0x1bfe0) | 1
        self.f_ok = bl_target(code, 0x1c356) | 1
        self.f_move = bl_target(code, 0x1c1e4) | 1
        self.f_mode = bl_target(code, 0x1c1aa) | 1
        u.mem_write(0x169d48, b"\x01")            # output: the LCD (frame copies are sized from it)
        u.mem_write(0xd050033c, struct.pack('<I', s.canvas(0x4208)))
        self._extra = struct.unpack('<I', bytes(u.mem_read(0xd050033c, 4)))[0]   # the "live picture" behind the menu
        s.stub(0x471bc, ret=1)                    # OS queue post (leaving the menu): no task to wake here
        s.stub(0x4523c, ret=0)                    # RTC write (date editor): no clock chip here
        s.stub(0x12004, ret=0)                    # date format write-through to flash: no SPI flash here
        # same layout as 0x1BFBD's stack: row at +1 (sp+9), sub +2, state +8 (sp+0x10), prev +12
        self.base = s.alloc(16, bytes(16))
        self.st = self.base + 1          # row u8 @0, sub u8 @1, state u32 @4, prev u32 @8
        u.mem_write(self.base, struct.pack('<xBBxxxxxII', 0, 0xFF, prev, prev))
        u.mem_write(0x1941c0, struct.pack('<H', 0x103))
        self.prev = prev
        # frame pool refills (on the device the display task gives frames back)
        self.spare = [b for b in struct.unpack('<4I', bytes(u.mem_read(0x169DEC, 16))) if b]
        self.exited = False
        self.path = path
        if pre:
            pre(self)
        n = len(s.posted)
        s.call(self.f_enter, prev, prev, self.st, prev, max_insn=1_500_000_000)
        self.frame = self._last(n)

    def _last(self, n):
        fr = [b for a, b in self.s.posted[n:] if a == 0x1000000]
        return fr[-1] if fr else getattr(self, "frame", None)

    def state(self):
        row, sub, cur, prev = struct.unpack('<xBBxxxxxII', bytes(self.u.mem_read(self.base, 16)))
        return row, sub, cur, prev

    def _refill(self):
        u = self.u
        busy = {struct.unpack('<I', bytes(u.mem_read(a, 4)))[0] for a in (0x16a670, 0x16a678, 0x16a66c)}
        free = [b for b in self.spare if b not in busy][:4]
        u.mem_write(0x169DEC, struct.pack('<5I', *(free + [0] * 5)[:5]))

    def key(self, name):
        s, st = self.s, self.st
        self._refill()
        _, _, cur, prev = self.state()
        n = len(s.posted)
        if name == "OK":
            s.call(self.f_ok, st, st + 1, cur, prev, max_insn=1_500_000_000)
        elif name in ("UP", "DOWN"):
            s.call(self.f_move, st, st + 1, MSG[name], cur, prev, max_insn=1_500_000_000)
        elif name == "MODE":
            r = s.call(self.f_mode, st, st + 1, self.base + 8, self.base + 12, max_insn=1_500_000_000)
            if r == 7:
                self.exited = True
        self.frame = self._last(n)
        return self.frame

    def png(self, path, crop=None):
        self.s.canvas_png(self.frame, path, crop)
