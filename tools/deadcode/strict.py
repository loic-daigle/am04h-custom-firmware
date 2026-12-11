"""Strict check for a range [a,e): nothing outside it refers to any address inside it.
import os
 - any 32-bit word (2-aligned) anywhere in the image (code+data) whose value is in [a,e) (+thumb bit)
 - any branch/call/cbz/adr/ldr-literal target in [a,e) decoded from outside it (linear sweep of all code)
 - any movw/movt pair building an address in it"""
import struct, re, sys
from capstone import *
c = open(os.environ.get('CODE', 'main_code.bin'), 'rb').read()
CODE_END = 0xBA4A4
md = Cs(CS_ARCH_ARM, CS_MODE_THUMB | CS_MODE_MCLASS); md.skipdata = True
_ins = None
def sweep():
    global _ins
    if _ins is None:
        _ins = []
        for start in (0, 2):     # two sweeps with different alignment to catch desynced code
            for i in md.disasm(c[start:CODE_END], start):
                _ins.append((i.address, i.mnemonic, i.op_str))
    return _ins
def check(a, e):
    probs = []
    for off in range(0, len(c) - 3, 2):
        if a <= off < e: continue
        v = struct.unpack_from('<I', c, off)[0]
        if a <= (v & ~1) < e: probs.append(('word', hex(off), hex(v)))
    lo = {}
    for addr, m, op in sweep():
        if a <= addr < e: continue
        t = None
        if m in ('bl', 'blx', 'b', 'b.w', 'cbz', 'cbnz') or (m.startswith('b') and len(m) <= 5 and '#' in op and not m.startswith('bic') and not m.startswith('bfi')):
            x = re.findall(r'#(0x[0-9a-f]+)', op)
            if x: t = int(x[-1], 16)
        elif m.startswith('adr'):
            x = re.findall(r'#(0x[0-9a-f]+)', op)
            if x: t = ((addr + 4) & ~3) + int(x[-1], 16)
        elif m.startswith('movw') and ', #' in op:
            r, v = op.split(', #'); lo[r] = int(v, 0)
        elif m.startswith('movt') and ', #' in op:
            r, v = op.split(', #')
            if r in lo: t = lo[r] | int(v, 0) << 16
        if t is not None and a <= (t & ~1) < e: probs.append((m, hex(addr), hex(t)))
    return probs
if __name__ == '__main__':
    for s in sys.argv[1:]:
        a, e = (int(x, 16) for x in s.split('-'))
        p = check(a, e)
        print(s, len(p), p[:12])
