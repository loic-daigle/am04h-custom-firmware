"""Render real firmware menu screens in the emulator (stock or modded image)."""
import sys, struct, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from emu import System

def boot(path):
    s = System(path)
    s.u.mem_write(0x193b6c, struct.pack('<I', 1))            # language: English
    bufs = [s.canvas(0x4208) for _ in range(4)]               # frame-buffer pool (live image stand-in)
    s.u.mem_write(0x169DEC, struct.pack('<5I', *bufs, 0))
    s.u.mem_write(0x16a66c, struct.pack('<I', s.canvas(0x4208)))   # menu background frame (frozen live image)
    return s

def setting_page(path, tab=0x102, sel=0, page_fn=0x18cfd):
    s = boot(path)
    st = s.alloc(64, bytes([sel] + [0] * 63))
    s.call(0x19c69, tab, 0, st, max_insn=200_000_000)        # state enter: buffers, preload
    if page_fn:
        s.call(page_fn)                                       # menu table: base string id, count, title
    s.u.mem_write(0x16a677, b"\0")                          # 'entering' flag cleared, like after the first frame
    n = len(s.posted)
    s.call(0x19b8d, tab, 0, st, max_insn=200_000_000)        # draw the page
    shown = [b for a, b in s.posted[n:] if a == 0x1000000]    # frame sent to the display task
    return s, shown[-1]

if __name__ == "__main__":
    path, out = sys.argv[1], sys.argv[2]
    tab = int(sys.argv[3], 16) if len(sys.argv) > 3 else 0x102
    s, cv = setting_page(path, tab)
    print([l.strip() for l in s.log if 'msg send' not in l][-6:])
    s.canvas_png(cv, out)
