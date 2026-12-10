"""Decompile a list of functions, one file each in dec/, with a per-function time limit."""
import sys, pickle, signal, os
from load import *
p = project(); kb = pickle.load(open('kb.pickle','rb')); p.kb = kb
cfg = kb.cfgs.get_most_accurate()
os.makedirs('dec', exist_ok=True)
class TO(Exception): pass
def h(*a): raise TO()
signal.signal(signal.SIGALRM, h)
for s in sys.argv[2:] if sys.argv[1] == '-l' else open(sys.argv[1]).read().split():
    a = int(s, 16); out = f'dec/{a:#x}.c'
    if os.path.exists(out): continue
    signal.alarm(120)
    try:
        f = kb.functions.get_by_addr(a)
        d = p.analyses.Decompiler(f, cfg=cfg)
        txt = d.codegen.text if d.codegen else '<no codegen>'
    except TO: txt = '<timeout>'
    except Exception as e: txt = f'<fail {e}>'
    signal.alarm(0)
    open(out, 'w').write(txt); print(s, len(txt), flush=True)
