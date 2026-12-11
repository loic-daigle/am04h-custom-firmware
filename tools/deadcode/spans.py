import struct, re
import os
from capstone import *
c = open(os.environ.get('CODE', 'main_code.bin'), 'rb').read()
mark = open('./reach.bin', 'rb').read()
md = Cs(CS_ARCH_ARM, CS_MODE_THUMB | CS_MODE_MCLASS)
# text end: last reached instruction
last = max(i for i, x in enumerate(mark) if x == 1)
print('last reached instruction', hex(last))
spans = []
a = 0
while a < last:
    if mark[a] == 0:
        b = a
        while b < len(mark) and mark[b] == 0: b += 1
        if b - a >= 512: spans.append((a, b))
        a = b
    else: a += 1
def codeish(a, b):
    n = bl = bad = 0
    for ins in md.disasm(c[a:b], a):
        n += 1
        if ins.mnemonic == 'bl': bl += 1
    return n, bl
spans.sort(key=lambda s: s[0] - s[1])
for a, b in spans[:40]:
    n, bl = codeish(a, b)
    strs = []
    for ins in md.disasm(c[a:b], a):
        if ins.mnemonic.startswith('ldr') and '[pc' in ins.op_str:
            mm = re.search(r'#(-?0x[0-9a-f]+|-?\d+)', ins.op_str)
            la = ((ins.address + 4) & ~3) + (int(mm.group(1), 0) if mm else 0)
            if la + 4 <= len(c):
                v = struct.unpack_from('<I', c, la)[0]
                if v < len(c):
                    m = re.match(rb'[ -~]{5,}', c[v:v + 50])
                    if m: strs.append(m.group().decode()[:40])
    print(hex(a), hex(b), b - a, 'ins', n, 'bl', bl, strs[:4])
