"""Build a map literal_address -> [(insn_addr, reg)] for every PC-relative load in the code."""
import struct, re, pickle
from capstone import *
c = open('main_code.bin', 'rb').read()
md = Cs(CS_ARCH_ARM, CS_MODE_THUMB | CS_MODE_MCLASS); md.skipdata = True
lm = {}
for i in md.disasm(c[:0xBA4A4], 0):
    if i.mnemonic.startswith('ldr') and '[pc' in i.op_str:
        m = re.search(r'#(-?0x[0-9a-f]+|-?\d+)', i.op_str)
        la = ((i.address + 4) & ~3) + (int(m.group(1), 0) if m else 0)
        lm.setdefault(la, []).append((i.address, i.op_str.split(',')[0]))
pickle.dump(lm, open('litmap.pickle', 'wb'))
print(len(lm))
