import sys
import os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import strict
mark = open('./reach.bin', 'rb').read()
rs = [tuple(int(x, 16) for x in s.split('-')) for s in sys.argv[1:]]
inside = lambda x: any(a <= x < b for a, b in rs)
bad = []
for a, b in rs:
    for p in strict.check(a, b):
        src = int(p[1], 16)
        if inside(src): continue
        bad.append(p)
    reached = sum(1 for k in range(a, b) if mark[k])
    print(hex(a), hex(b), 'reached bytes inside', reached)
print('external references:', len(bad), bad[:10])
