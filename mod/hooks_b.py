"""Phase B hook list = phase A + measure (layout of right-aligned / centred text)."""
import json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import hooks_a
def sites():
    cs = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "menu_callsites.json")))
    out = hooks_a.sites() + [(int(a, 16), 0x14b94, "hk_measure") for a in cs["measure"]]
    return sorted(out)
if __name__ == "__main__":
    s = sites(); print(len(s))
    print(" ".join(f"--hook {a:#x}={h} --expect {a:#x}={o:#x}" for a, o, h in s))
