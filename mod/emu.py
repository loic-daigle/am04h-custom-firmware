#!/usr/bin/env python3
"""emu.py - run firmware / injected functions in a Cortex-M4 emulator (unicorn).

Memory is laid out like the device after reset: decompressed code at 0x0, .data copied to
0x120000, .bss zeroed, 32 MB RAM. Functions that only touch RAM (drawing, string, font code)
run as on the device; anything touching peripherals stops the emulation with an error.
"""
import struct
import sys
import os

from unicorn import Uc, UcError, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS, UC_HOOK_MEM_UNMAPPED
from unicorn.arm_const import (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3,
                               UC_ARM_REG_SP, UC_ARM_REG_LR, UC_ARM_REG_PC)

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
from gpres import gpzp_decompress  # noqa: E402

DATA_IMG, DATA_RAM, DATA_END, BSS_END = 0xBA4A4, 0x120000, 0x15E820, 0x1EAB3C
RAM = 0x2000000
STACK_TOP = 0x1ECB40
RET = 0x1FFFFF0            # return address trap (in RAM, never executed)
SCRATCH = 0x1800000        # free heap area used for test buffers


class Emu:
    def __init__(self, fw_path=None, code=None):
        if code is None:
            code, _ = gpzp_decompress(open(fw_path, "rb").read(), 0x10200)
        self.code = code
        u = self.u = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
        u.mem_map(0, RAM)
        u.mem_write(0, bytes(code))
        u.mem_write(DATA_RAM, bytes(code[DATA_IMG:DATA_IMG + (DATA_END - DATA_RAM)]))
        u.mem_write(DATA_END, b"\0" * (BSS_END - DATA_END))
        self.bad = []

        def unmapped(uc, access, addr, size, value, ud):
            self.bad.append((access, hex(addr), hex(uc.reg_read(UC_ARM_REG_PC))))
            return False
        u.hook_add(UC_HOOK_MEM_UNMAPPED, unmapped)
        self.heap = SCRATCH

    def alloc(self, n, data=None):
        a = self.heap
        self.heap += (n + 15) & ~15
        self.u.mem_write(a, data if data is not None else b"\0" * n)
        return a

    def call(self, fn, *args, max_insn=50_000_000):
        u = self.u
        regs = [UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3]
        sp = STACK_TOP - 0x100
        stack_args = list(args[4:])
        sp -= 4 * len(stack_args)
        for i, v in enumerate(stack_args):
            u.mem_write(sp + 4 * i, struct.pack("<I", v & 0xFFFFFFFF))
        for r, v in zip(regs, args[:4]):
            u.reg_write(r, v & 0xFFFFFFFF)
        u.reg_write(UC_ARM_REG_SP, sp)
        u.reg_write(UC_ARM_REG_LR, RET | 1)
        try:
            u.emu_start(fn | 1, RET, count=max_insn)
        except UcError as e:
            raise RuntimeError(f"emulation error {e} at pc={u.reg_read(UC_ARM_REG_PC):#x}, bad={self.bad}")
        pc = u.reg_read(UC_ARM_REG_PC)
        if pc != RET:
            raise RuntimeError(f"did not return (pc={pc:#x}); instruction limit reached?")
        return u.reg_read(UC_ARM_REG_R0)

    def read(self, a, n):
        return bytes(self.u.mem_read(a, n))

    def canvas(self, fill=0):
        return self.alloc(1024 * 600 * 2, struct.pack("<H", fill) * (1024 * 600))

    def canvas_png(self, a, path, crop=None):
        from PIL import Image
        px = struct.unpack("<%dH" % (1024 * 600), self.read(a, 1024 * 600 * 2))
        im = Image.new("RGB", (1024, 600))
        im.putdata([(((v >> 11) & 31) * 255 // 31, ((v >> 5) & 63) * 255 // 63, (v & 31) * 255 // 31) for v in px])
        if crop:
            im = im.crop(crop)
        im.save(path)
        return im


# ---------------------------------------------------------------- high-level emulation (HLE)
from unicorn import UC_HOOK_CODE  # noqa: E402

FLASH_READ_256 = 0x458C8      # sub_458c8(flash_addr, dst): read 256 bytes from the SPI NOR
PRINTF = 0x266DC              # debug printf
HEAP_INIT = 0x453C0           # gp_malloc arena init (start, end)
NV_INIT = 0x45E59             # resource FS init (reads GPNV / GPAP headers + pack table)
UMI_RES_INIT = 0x14EB1        # GPRS.PAK: strings + fonts


class System(Emu):
    """Emu with flash reads served from a 2 MB flash image, printf captured, heap and resources
    initialised the way the firmware does at boot."""

    def __init__(self, flash_path, verbose=False):
        self.flash = open(flash_path, "rb").read()
        super().__init__(flash_path)
        u = self.u
        u.mem_map(0xE0000000, 0x100000)          # Cortex-M system control space (NVIC/SCB)
        u.mem_map(0xC0000000, 0x400000)          # peripheral registers: plain RAM (reads 0) so
        u.mem_map(0xD0000000, 0x2000000)         # init code that only pokes registers can run
        self.log = []
        self.verbose = verbose

        def code_hook(uc, addr, size, ud):
            if addr == FLASH_READ_256:
                src = uc.reg_read(UC_ARM_REG_R0); dst = uc.reg_read(UC_ARM_REG_R1)
                uc.mem_write(dst, self.flash[src:src + 256])
                self._ret(uc)
            elif addr == PRINTF:
                fmt = self._cstr(uc.reg_read(UC_ARM_REG_R0))
                self.log.append(fmt)
                if self.verbose:
                    print("[fw]", fmt.rstrip())
                self._ret(uc)
        for a in (FLASH_READ_256, PRINTF):
            u.hook_add(UC_HOOK_CODE, code_hook, begin=a, end=a)
        self.posted = []
        self.stub(0x8C88, self._post)            # sub_8c89: post message to a task (display etc.)
        self.call(HEAP_INIT, 0x1ECB44, 0x1FFFFFF & ~3)
        self.heap = SCRATCH
        r = self.call(NV_INIT)
        r2 = self.call(UMI_RES_INIT)
        self.ok = (r == 0 and r2 == 0)

    def stub(self, addr, fn=None, ret=0):
        """Replace the function at addr: fn(uc) is called (its return value -> r0), then return."""
        def h(uc, a, size, ud):
            r = fn(uc) if fn else ret
            uc.reg_write(UC_ARM_REG_R0, (r or 0) & 0xFFFFFFFF)
            uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
        self.u.hook_add(UC_HOOK_CODE, h, begin=addr & ~1, end=addr & ~1)

    def _post(self, uc):
        self.posted.append((uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1)))
        return 0

    def _ret(self, uc):
        uc.reg_write(UC_ARM_REG_R0, 0)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    def _cstr(self, a):
        b = bytes(self.u.mem_read(a, 200))
        return b.split(b"\0")[0].decode("latin-1")
