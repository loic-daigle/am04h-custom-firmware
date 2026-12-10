"""Thumb disassembler with literal/string annotation.  python dis.py START [END|+LEN]"""
import sys, struct, re
from capstone import *
c = open('main_code.bin', 'rb').read()
DATA_IMG, DATA_RAM = 0xBA4A4, 0x120000
md = Cs(CS_ARCH_ARM, CS_MODE_THUMB | CS_MODE_MCLASS); md.skipdata = True
def s_at(a):
    if a < len(c):
        m = re.match(rb'[ -~\r\n]{4,}', c[a:a+80])
        if m: return repr(m.group().decode())[:70]
    return ''
def ann(v):
    t = f'{v:#x}'
    s = s_at(v)
    if s: t += ' ' + s
    elif DATA_RAM <= v < DATA_RAM + 0x3E820: t += ' (data)'
    return t
def dis(a, e):
    for i in md.disasm(c[a:e], a):
        x = ''
        if i.mnemonic.startswith('ldr') and '[pc' in i.op_str:
            m = re.search(r'#(-?0x[0-9a-f]+|-?\d+)', i.op_str)
            off = int(m.group(1), 0) if m else 0
            la = ((i.address + 4) & ~3) + off
            if la + 4 <= len(c): x = '  ; =' + ann(struct.unpack_from('<I', c, la)[0])
        elif i.mnemonic in ('bl', 'b.w', 'blx'):
            x = ''
        print(f'{i.address:#07x}  {i.mnemonic:8s} {i.op_str}{x}')
if __name__ == '__main__':
    a = int(sys.argv[1], 16) & ~1
    e = sys.argv[2] if len(sys.argv) > 2 else '+0x100'
    e = a + int(e[1:], 16) if e.startswith('+') else int(e, 16)
    dis(a, e)
