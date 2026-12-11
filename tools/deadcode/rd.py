"""Recursive-descent reachability at instruction level.
import os
Roots: reset/vector words, the entry, every 2-aligned word anywhere in the image with the thumb bit
set pointing into code, movw/movt pairs, adr targets reached. Follows fall-through, branches,
calls, cbz, tbb/tbh tables (bounded by the preceding cmp). Marks literal pool words as data.
Output: reach.bin (1 byte per code byte: 1 instr, 2 literal/table)."""
import struct, re, sys, pickle
from capstone import *
from capstone.arm import *
c = open(os.environ.get('CODE', 'main_code.bin'), 'rb').read()
END = 0xBA4A4
md = Cs(CS_ARCH_ARM, CS_MODE_THUMB | CS_MODE_MCLASS); md.detail = True
mark = bytearray(END)
roots = set()
for off in range(0, len(c) - 3, 2):
    v = struct.unpack_from('<I', c, off)[0]
    if v & 1 and 0x100 <= v < END: roots.add(v & ~1)
roots.add(0x493c8)
work = list(roots)
cache = {}
def dec(a):
    if a in cache: return cache[a]
    r = next(md.disasm(c[a:a + 4], a, 1), None)
    cache[a] = r
    return r
UNCOND = ('b', 'b.w')
def imm_target(ins):
    for op in ins.operands:
        if op.type == ARM_OP_IMM: return op.imm
    return None
last_cmp = {}
visited = set()
while work:
    a = work.pop()
    prev_cmp = None
    while 0 <= a < END and a not in visited:
        ins = dec(a)
        if ins is None: break
        visited.add(a)
        for k in range(ins.size): mark[a + k] = 1
        m = ins.mnemonic
        # literal loads
        if m.startswith('ldr') and 'pc' in ins.op_str and '[' in ins.op_str:
            mm = re.search(r'#(-?0x[0-9a-f]+|-?\d+)', ins.op_str)
            la = ((a + 4) & ~3) + (int(mm.group(1), 0) if mm else 0)
            sz = 8 if m.startswith('ldrd') else 4
            for k in range(sz):
                if 0 <= la + k < END and not mark[la + k]: mark[la + k] = 2
        if m.startswith('adr'):
            t = imm_target(ins)
            if t is not None:
                t = ((a + 4) & ~3) + t if t < a else t
        if m.startswith('cmp'):
            ops = ins.operands
            if len(ops) == 2 and ops[1].type == ARM_OP_IMM: prev_cmp = ops[1].imm
        if m in ('tbb', 'tbh'):
            n = (prev_cmp or 0) + 1
            base = a + 4
            es = 1 if m == 'tbb' else 2
            for k in range(n * es):
                if base + k < END: mark[base + k] = 2
            for i in range(n):
                v = c[base + i] if es == 1 else struct.unpack_from('<H', c, base + 2 * i)[0]
                work.append(base + 2 * v)
            break
        is_branch = m in ('b', 'b.w', 'bl', 'blx', 'cbz', 'cbnz') or re.fullmatch(r'b(eq|ne|cs|hs|cc|lo|mi|pl|vs|vc|hi|ls|ge|lt|gt|le)(\.w)?', m)
        if is_branch:
            t = imm_target(ins)
            if t is not None and 0 <= t < END: work.append(t)
            if m in UNCOND: break
        # returns / indirect jumps end the block
        if m in ('bx',) or (m.startswith('pop') and 'pc' in ins.op_str) or (m.startswith('ldm') and 'pc' in ins.op_str) \
           or (m.startswith('ldr') and ins.op_str.startswith('pc')) or (m == 'mov' and ins.op_str.startswith('pc')):
            break
        if m.startswith('it'):
            pass
        a += ins.size
open('./reach.bin', 'wb').write(bytes(mark))
print('reached instr bytes', sum(1 for x in mark if x == 1), 'data', sum(1 for x in mark if x == 2), 'of', END)
