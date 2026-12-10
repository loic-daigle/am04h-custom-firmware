#!/usr/bin/env python3
"""audit.py - render EVERY screen our code draws and check it against the layout rules.

    python mod/audit.py out/FW_full.bin        -> audit/index.html (all screens) + report

Each screen is drawn by the real firmware code in the emulator (menus, every selection, sub-menus,
date editor fields, pop-ups, USB, live view states, mod menu). Every drawing call of our SDK is
recorded (text runs, icons, rounded rectangles) and checked:

  R1  nothing drawn outside the screen
  R2  text runs do not overlap each other (a redraw of the same text in place is allowed)
  R3  text / icons (their visible pixels) on an accent pill fit inside it: 2 px from top and
      bottom, clear of round pill ends (h/4, max 8 px), 3 px from the sides of square-ish chips
  R4  text / icons on an accent pill are vertically centred on it (+-2 px)
  R5  accent pills keep a margin (>= 3 px) from the edges of the card / panel they sit in,
      and from the header / footer cards
  R6  nothing is drawn by the stock fallback (an old low-res image or text scaled up)
Exit code 1 if any rule fails."""
import html, os, struct, sys
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(ROOT, "tools"))
from unicorn import UC_HOOK_CODE  # noqa: E402
from unicorn.arm_const import UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_SP  # noqa: E402
from PIL import Image, ImageDraw  # noqa: E402
import screens, verify  # noqa: E402
from live import Live  # noqa: E402
import assetpack  # noqa: E402

W, H = 1024, 600


def rgb565(r, g, b): return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)
ACCENT = rgb565(90, 200, 250)
CONTAINERS = {rgb565(11, 14, 19): "panel", rgb565(21, 26, 34): "card"}


class Font:
    """Glyph metrics of the pack font (same generator as the device's)."""
    def __init__(self, scale):
        fp = os.path.join(ROOT, "assets", "fonts", "Inter-Bold.otf")
        data, _ = assetpack.build_font(fp, int(round(34 * scale / 2.5)))
        _, self.asc, self.first, n = struct.unpack_from("<HHHH", data, 0)
        self.g = [struct.unpack_from("<BBbbBBHI", data, 8 + 12 * i) for i in range(n)]
        hg = self.glyph("H")
        self.cap = hg[1]

    def glyph(self, ch):
        c = ord(ch)
        if not (self.first <= c < self.first + len(self.g)): c = ord("?")
        return self.g[c - self.first]

    def ink(self, s, x, base):
        """ink bbox (x0, y0, x1, y1) and advance end"""
        x0 = y0 = 1 << 30; x1 = y1 = -(1 << 30)
        for ch in s:
            w, h, xo, yo, adv = self.glyph(ch)[:5]
            if w and h:
                gx, gy = x + xo, base - self.asc + yo
                x0, y0, x1, y1 = min(x0, gx), min(y0, gy), max(x1, gx + w), max(y1, gy + h)
            x += adv
        return (x0, y0, x1, y1), x


class Recorder:
    def __init__(self, emu, syms, font):
        self.u, self.font, self.items = emu.u, font, []
        hooks = {"g_text": self.on_text, "g_rrect": self.on_rrect, "g_icon2": self.on_icon,
                 "g_icon2w": self.on_icon, "g_iconc": self.on_icon}
        for name in ("scratch_present", "fallback_text"):
            assert name in syms, f"{name} not visible: keep it noinline"
            if name in syms:
                self.u.hook_add(UC_HOOK_CODE, lambda uc, addr, sz, n: self.on_fallback(n), user_data=name,
                                begin=syms[name] & ~1, end=syms[name] & ~1)
        def wiped(uc, addr, sz, ud):               # 0x4628C(dst, src, n): a whole-canvas copy (snapshot
            dst = uc.reg_read(UC_ARM_REG_R0)       # restore) hides what was drawn on dst before
            self.items[:] = [i for i in self.items if i.get("fb") != dst]
        self.u.hook_add(UC_HOOK_CODE, wiped, begin=0x4628c, end=0x4628c)
        for a, what in ((0x6038, "stock message box"), (0x5F58, "stock message box"), (0x6674, "stock blue panel"), (0x7874, "stock playback date")):
            self.u.hook_add(UC_HOOK_CODE, lambda uc, addr, sz, w: self.items.append(
                {"k": "fallback", "what": w, "box": (0, 0, 0, 0), "fb": None}), user_data=what, begin=a, end=a)
        for name, fn in hooks.items():
            a = syms[name] & ~1
            self.u.hook_add(UC_HOOK_CODE, lambda uc, addr, sz, f: f(), user_data=fn, begin=a, end=a)

    def regs(self):
        r = [self.u.reg_read(x) for x in (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3)]
        sp = self.u.reg_read(UC_ARM_REG_SP)
        st = struct.unpack("<4i", bytes(self.u.mem_read(sp, 16)))
        return r, st

    @staticmethod
    def s32(v): return v - (1 << 32) if v & 0x80000000 else v

    def on_text(self):
        r, st = self.regs()
        s = bytes(self.u.mem_read(r[1], 64)).split(b"\0")[0].decode("latin-1")
        x, base = self.s32(r[2]), self.s32(r[3])
        box, end = self.font.ink(s, x, base)
        it = self.items[-1] if self.items else None
        # characters drawn one by one (tabular digits): join them into one run
        if it and it["k"] == "text" and it["base"] == base and it["fb"] == r[0] and 0 <= x - it["end"] <= 2 * self.font.asc and it["one"] and len(s) == 1:
            b = it["box"]
            it["box"] = (min(b[0], box[0]), min(b[1], box[1]), max(b[2], box[2]), max(b[3], box[3]))
            it["s"] += s; it["end"] = end
            return
        self.items.append({"k": "text", "s": s, "box": box, "base": base, "end": end, "fb": r[0], "one": len(s) == 1})

    def on_rrect(self, ):
        r, st = self.regs()
        x, y, w = self.s32(r[1]), self.s32(r[2]), self.s32(r[3])
        h, rad, c, a = st
        self.items.append({"k": "rect", "box": (x, y, x + w, y + h), "c": c & 0xFFFF, "a": a, "r": rad, "fb": r[0]})

    def on_fallback(self, name):
        r, st = self.regs()
        what = f"old image {r[2]}x{r[3]} at ({r[0]},{r[1]})" if name == "scratch_present" else "old text"
        self.items.append({"k": "fallback", "what": what, "box": (0, 0, 0, 0), "fb": None})

    def on_icon(self):
        r, st = self.regs()
        etype, ew, eh = struct.unpack("<HHH", bytes(self.u.mem_read(r[1] + 4, 6)))
        x, y = self.s32(r[3]), st[0]
        bpp = 3 if etype == 3 else 2
        d = bytes(self.u.mem_read(r[2], ew * eh * bpp))
        ink = [(i % ew, i // ew) for i in range(ew * eh)
               if (d[i * 3 + 2] if bpp == 3 else d[i * 2]) > 40]       # visible glyph pixels
        if ink:
            xs, ys = [p[0] for p in ink], [p[1] for p in ink]
            box = (x + min(xs), y + min(ys), x + max(xs) + 1, y + max(ys) + 1)
        else:
            box = (x, y, x, y)
        self.items.append({"k": "icon", "box": box, "fb": r[0]})


def inside(a, b, m=0):
    return a[0] >= b[0] + m and a[1] >= b[1] + m and a[2] <= b[2] - m and a[3] <= b[3] - m


def overlap(a, b):
    return min(a[2], b[2]) - max(a[0], b[0]) > 1 and min(a[3], b[3]) - max(a[1], b[1]) > 1


def check(items, fb, font):
    """items drawn on the shown frame fb -> list of rule violations"""
    its = [i for i in items if i["fb"] == fb]
    # drop what a later opaque card covers (the page under an option card / dialog)
    covers = [(n, i["box"]) for n, i in enumerate(its)
              if i["k"] == "rect" and i["c"] in CONTAINERS and i["a"] >= 15]
    its = [i for n, i in enumerate(its) if not any(m > n and overlap(i["box"], cb) for m, cb in covers)]
    errs = [f"R6 stock fallback: {i['what']}" for i in items if i["k"] == "fallback"]
    texts = [i for i in its if i["k"] == "text" and i["box"][0] < i["box"][2]]
    pills = [i for i in its if i["k"] == "rect" and i["c"] == ACCENT and i["a"] >= 15]
    conts = [i for i in its if i["k"] == "rect" and i["c"] in CONTAINERS and i["a"] >= 15]
    for i in its:
        b = i["box"]
        if i["k"] in ("text", "icon") and not inside(b, (0, 0, W, H)):
            errs.append(f"R1 off screen: {i.get('s', i['k'])} {b}")
    for a in range(len(texts)):
        for b in range(a + 1, len(texts)):
            ta, tb = texts[a], texts[b]
            same = ta["s"] == tb["s"] and all(abs(p - q) <= 1 for p, q in zip(ta["box"], tb["box"]))
            sub = ta["s"].find(tb["s"]) >= 0 or tb["s"].find(ta["s"]) >= 0
            if overlap(ta["box"], tb["box"]) and not same and not sub:
                errs.append(f"R2 texts overlap: '{ta['s']}' {ta['box']} / '{tb['s']}' {tb['box']}")
    for p in pills:
        pb = p["box"]
        ph = pb[3] - pb[1]
        pcy = (pb[1] + pb[3]) / 2
        for i in its:
            if i["k"] == "rect": continue
            b = i["box"]
            cx, cy = (b[0] + b[2]) / 2, (b[1] + b[3]) / 2
            if not (pb[0] <= cx <= pb[2] and pb[1] <= cy <= pb[3]): continue
            if b[2] - b[0] > pb[2] - pb[0]: continue          # a wider text behind the pill (date line)
            name = i.get("s", "icon")
            m = min(ph // 4, 8) if p["r"] >= ph // 2 - 2 else 3    # round ends: keep clear of them; square-ish chip: 3 px
            if not inside(b, (pb[0] + m, pb[1] + 2, pb[2] - m, pb[3] - 2)):
                errs.append(f"R3 '{name}' {b} does not fit in its pill {pb}")
            mid = (i["base"] - font.cap / 2) if i["k"] == "text" else cy
            if abs(mid - pcy) > 2:
                errs.append(f"R4 '{name}' centred at y {mid:.1f}, pill centre {pcy:.1f}")
        # container: the smallest card/panel holding the pill
        holders = [c for c in conts if inside(pb, c["box"])]
        if holders:
            c = min(holders, key=lambda c: (c["box"][2] - c["box"][0]) * (c["box"][3] - c["box"][1]))
            cb = c["box"]
            if not inside(pb, cb, 3):
                errs.append(f"R5 pill {pb} touches its {CONTAINERS[c['c']]} {cb}")
        for c in conts:
            if c["c"] == rgb565(21, 26, 34) and not inside(pb, c["box"]) and overlap(pb, (c["box"][0], c["box"][1] - 3, c["box"][2], c["box"][3] + 3)):
                errs.append(f"R5 pill {pb} closer than 3 px to card {c['box']}")
    return errs


def scenarios():
    """(name, fn(path) -> (emu, frame_ptr)) for every screen"""
    def menu(tab, sel, fn=None, args=None, pre=None):
        def run(path, rec_factory):
            s = screens.boot(path)
            rec = rec_factory(s)
            st = s.alloc(64, bytes([sel] + [0] * 63))
            for t, f in enumerate(verify.PAGE_FN.values()):
                s.u.mem_write(0x16a664 + 0x24 + 4 * t, struct.pack("<I", f))
            s.call(0x19c69, tab, 0, st, max_insn=3_000_000_000)
            s.call(verify.PAGE_FN[tab])
            s.u.mem_write(0x16a677, b"\0")
            if pre: pre(s)
            n = len(s.posted)
            if fn: s.call(fn, *args, max_insn=300_000_000)
            else: s.call(0x19b8d, tab, 0, st, max_insn=300_000_000)
            fr = [b for a, b in s.posted[n:] if a == 0x1000000]
            return s, rec, fr[-1] if fr else struct.unpack("<I", bytes(s.u.mem_read(0x16a670, 4)))[0]
        return run
    out = []
    pages = {0x100: ("Video", 3), 0x101: ("Still", 6), 0x102: ("Playback", 2), 0x103: ("Setup", 9)}
    for tab, (name, n) in pages.items():
        for sel in range(n):
            out.append((f"{name} row {sel}", menu(tab, sel)))
    for fmt, fname in ((0, "Y/M/D"), (1, "M/D/Y"), (2, "D/M/Y")):
        for f in range(7):
            def pre(s, fmt=fmt): s.u.mem_write(0x16a682, bytes([fmt]))     # the editor's date format
            out.append((f"Date/time {fname} field {f}", menu(0x103, 0, 0x1a98d, (f,), pre)))
    for n in (2, 3, 4):
        for sel in range(n):
            def pre(s, n=n): s.u.mem_write(0x16a666, bytes([116, n]))
            out.append((f"Sub-menu {n} options, sel {sel}", menu(0x103, 0, 0x1a209, (sel, 0), pre)))
    out.append(("Insert SD", menu(0x100, 0, 0x193b5, ())))
    out.append(("USB", "usb"))
    for name, setup in [("Live", lambda lv: lv.icons(4, 5, 16)),
                        ("Live video badges", lambda lv: (lv.icons(4, 6, 16), lv.badges(0x1e125))),
                        ("Live photo badges", lambda lv: (lv.icons(4, 5, 16), lv.badges(0x18029, 0x181c1))),
                        ("Live recording", lambda lv: (lv.icons(4, 6, 10, 16), lv.recording(0, 12, 34), lv.stamp(1))),
                        ("Live grid + large crosshair", lambda lv: (lv.icons(4, 5, 16), lv.cfg(0, 2), lv.cfg(1, 1))),
                        ("Live freeze", "freeze")] + \
                       [("Playback file date", lambda lv: (lv.state(0x102), lv.icons(4, 7, 42),
                          lv.u.mem_write(0x16a5e0, __import__("struct").pack("<6I", 52, 37, 14, 10, 12, 2026)),
                          lv.u.mem_write(0x169d48 + 0x11c, __import__("struct").pack("<I", 3)))),
                        ("Live, all status icons", lambda lv: lv.icons(4, 5, 16, 9, 13, 49, 50, 77))] + \
                       [(f"Message {sid}", lambda lv, sid=sid: (lv.icons(4, 6, 16), lv.cfg(0, 1), lv.message(sid)))
                        for sid in (136, 142, 153)] + \
                       [(f"Mod menu row {k}", lambda lv, k=k: (lv.icons(4, 5, 16), lv.key(5, 40), [lv.key(4, 3) for _ in range(k)]))
                        for k in range(7)]:
        out.append((name, ("live", setup)))
    # our menu engine (menu.c), driven key by key: every row of every tab, our option cards and
    # the stock dialogs opened from our pages
    tabs = {0x100: ("Video", 3), 0x101: ("Photo", 7), 0x102: ("Playback", 2)}
    for prev, (tname, n) in tabs.items():
        for r in range(n):
            out.append((f"Menu {tname} row {r}", ("menu", prev, ["DOWN"] + ["DOWN"] * r)))
    for r in range(5):
        out.append((f"Menu Tools row {r}", ("menu", 0x100, ["MODE"] + ["DOWN"] * r + ["UP", "DOWN"])))
        out.append((f"Menu Tools options {r}", ("menu", 0x100, ["MODE", "DOWN"] + ["DOWN"] * r + ["UP", "OK"])))
    for r in range(9):
        out.append((f"Menu Setup row {r}", ("menu", 0x100, ["MODE", "MODE"] + ["DOWN"] * r + ["UP", "DOWN"])))
    for label, keys in (("Version", ["UP", "OK"]), ("Reset confirm", ["UP", "UP", "OK"]),
                        ("Format confirm", ["UP", "UP", "UP", "OK"]), ("Format confirm, Confirm", ["UP", "UP", "UP", "OK", "DOWN"]),
                        ("Date editor", ["OK"]), ("Auto power off options", ["DOWN", "DOWN", "OK"])):
        out.append((f"Menu Setup {label}", ("menu", 0x100, ["MODE", "MODE", "DOWN"] + keys)))
    out.append(("Menu Playback delete", ("menu", 0x102, ["DOWN", "OK"])))
    out.append(("Menu Playback protect", ("menu", 0x102, ["DOWN", "DOWN", "OK", "DOWN"])))
    return out


def main():
    fw = sys.argv[1]
    syms = {l.split()[1]: int(l.split()[0], 16) for l in open(fw + ".syms")}
    t = open(os.path.join(HERE, "src", "theme.h")).read()
    import re
    scale = int(re.search(r"SC_NUM (\d+)", t).group(1)) / int(re.search(r"SC_DEN (\d+)", t).group(1))
    font = Font(scale)
    outd = os.path.join(ROOT, "audit")
    os.makedirs(outd, exist_ok=True)
    report, fails = [], 0
    for name, sc in scenarios():
        try:
            if sc == "usb":
                s = screens.boot(fw); rec = Recorder(s, syms, font)
                n = len(s.posted)
                cv = s.canvas(0x4208)
                s.u.mem_write(0x16a670, struct.pack("<I", cv))
                st = s.alloc(16, bytes([1, 0, 0, 0]))
                s.call(0x1945d, 0, 0, st, cv, max_insn=300_000_000)
                fr = [b for a, b in s.posted[n:] if a == 0x1000000]
                fr = fr[-1] if fr else struct.unpack("<I", bytes(s.u.mem_read(0x16a670, 4)))[0]
                img = Image.frombytes("RGB", (W, H), b"")  if False else None
                s.canvas_png(fr, "/tmp/_a.png"); img = Image.open("/tmp/_a.png").convert("RGB")
            elif isinstance(sc, tuple) and sc[0] == "menu":
                from menusim import MenuSim
                m = MenuSim(fw, sc[1])
                rec = Recorder(m.s, syms, font)
                for k in sc[2][:-1]:
                    m.key(k)
                rec.items.clear()
                m.key(sc[2][-1])
                fr = m.frame
                m.png("/tmp/_a.png"); img = Image.open("/tmp/_a.png").convert("RGB")
            elif isinstance(sc, tuple):
                lv = Live(fw)
                rec = Recorder(lv.s, syms, font)
                if sc[1] == "freeze":
                    lv.icons(4, 5, 16); lv.key(4, 40)
                else:
                    sc[1](lv)
                rec.items.clear()
                img = Live.image(lv.show()); fr = lv.fr
            else:
                rec_holder = {}
                s, rec, fr = sc(fw, lambda s: rec_holder.setdefault("r", Recorder(s, syms, font)))
                s.canvas_png(fr, "/tmp/_a.png"); img = Image.open("/tmp/_a.png").convert("RGB")
            errs = check(rec.items, fr, font)
        except Exception as e:
            img, errs = Image.new("RGB", (W, H), (80, 0, 0)), [f"EMULATION ERROR {e}"]
        fails += bool(errs)
        fn = name.lower().replace(" ", "_").replace("/", "_").replace("+", "") + ".png"
        if errs:                                   # mark the problems on the picture
            d = ImageDraw.Draw(img)
            d.rectangle([0, 0, W - 1, H - 1], outline=(255, 40, 40), width=4)
        img.save(os.path.join(outd, fn))
        report.append((name, fn, errs))
        print(("FAIL " if errs else "ok   ") + name + "".join("\n       " + e for e in errs))
    with open(os.path.join(outd, "index.html"), "w") as f:
        f.write("<!doctype html><meta charset=utf-8><title>AM04H audit</title><style>body{background:#111;color:#ddd;"
                "font:13px system-ui;margin:20px}figure{display:inline-block;margin:0 14px 20px 0;vertical-align:top;width:512px}"
                "img{width:512px;border:1px solid #333}.bad{color:#f66}</style>"
                f"<h1>Audit: {len(report) - fails}/{len(report)} screens pass</h1>")
        for name, fn, errs in report:
            f.write(f"<figure><img src='{fn}'><figcaption class={'bad' if errs else ''}>{html.escape(name)}"
                    + "".join(f"<br>{html.escape(e)}" for e in errs) + "</figcaption></figure>")
    print(f"\n{len(report) - fails}/{len(report)} screens pass -> {outd}/index.html")
    sys.exit(1 if fails else 0)


if __name__ == "__main__":
    main()
