import time, pickle, sys
from load import *
p = project()
t=time.time()
cfg = p.analyses.CFGFast(normalize=True, function_prologues=True, force_complete_scan=False,
                         regions=[(0, DATA_IMG)], data_references=True, cross_references=True)
print('functions', len(p.kb.functions), 'time %.0fs' % (time.time()-t))
with open('funcs.txt','w') as f:
    for a,fn in sorted(p.kb.functions.items()):
        f.write(f"{a:#x} {fn.size} {fn.name}\n")
import pickle
pickle.dump(p.kb, open('kb.pickle','wb'))
