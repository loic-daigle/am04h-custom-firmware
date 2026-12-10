"""Phase A hook list: every call to a drawing primitive inside the settings/menu module
(0x18C00-0x1C000), except the internal call of blit_named -> blit."""
import json, os
TARGET = {"blit": (0x191b4, "hk_blit"), "blit_named": (0x192cc, "hk_blit_named"),
          "text": (0x154e0, "hk_text"), "text2": (0x15564, "hk_text2")}
INTERNAL = {0x19300}            # inside fw_blit_named itself (0x192cd..): must stay original
def sites():
    cs = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "menu_callsites.json")))
    out = []
    for kind, (orig, hook) in TARGET.items():
        for site in cs[kind]:
            a = int(site, 16)
            if 0x192cc <= a < 0x193b4:   # body of fw_blit_named
                continue
            out.append((a, orig, hook))
    return sorted(out)
if __name__ == "__main__":
    s = sites(); print(len(s))
    print(" ".join(f"--hook {a:#x}={h} --expect {a:#x}={o:#x}" for a, o, h in s))
