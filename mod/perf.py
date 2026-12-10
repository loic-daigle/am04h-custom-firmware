"""perf.py - instructions our code adds to one live frame (recording, status icons, stamp, crosshair),
total and per function. Keep it well under ~1.5 M (a few ms at the SoC clock).
    python mod/perf.py out/FW_full.bin"""
import sys
import os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from live import Live
from unicorn import UC_HOOK_CODE
lv=Live(sys.argv[1])
lv.icons(4,6,10,16); lv.recording(0,1,2); lv.stamp(1)
lv.show(2)
n={'c':0}
def h(uc,a,s,u): n['c']+=1
hh=lv.u.hook_add(UC_HOOK_CODE,h,begin=0xB4B50,end=0xBA4A0)
lv.show(1)
print('our instructions per frame:',n['c'])
lv.u.hook_del(hh)
n['c']=0
hh=lv.u.hook_add(UC_HOOK_CODE,h)
lv.show(1)
print('total instructions in 0x81BC frame:',n['c'])
import bisect, collections
syms=sorted((int(l.split()[0],16),l.split()[1]) for l in open(sys.argv[1]+'.syms'))
addrs=[a for a,_ in syms]
cnt=collections.Counter()
def h2(uc,a,s,u):
    i=bisect.bisect_right(addrs,a)-1
    cnt[syms[i][1]]+=1
lv.u.hook_del(hh)
hh=lv.u.hook_add(UC_HOOK_CODE,h2,begin=0xB4B50,end=0xBA4A0)
lv.show(1)
for k,v in cnt.most_common(12): print(f'{v:9d} {k}')
