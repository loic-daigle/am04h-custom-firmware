"""Power-off logo matching the v3 blue boot logo (same card, same layout).
Lens 'off' (no blue core), 'Microscope' wordmark, muted 'Powering off' line.
Rendered at the panel's 1024x600 and squeezed to 640x480 (the firmware stretches it back).
Usage: python make_poweroff.py out.png
"""
import sys
from PIL import Image
sys.path.insert(0, __import__("os").path.dirname(__file__))
from variants import Canvas, lens

BG, AC = (0, 0, 0), (90, 200, 250)


def poweroff(W=1024, H=600):
    c = Canvas(W, H, BG)
    cx, cy = c.w // 2, int(c.h * 0.37)
    s = c.u(64)
    c.rrect(cx - s, cy - s, cx + s, cy + s, c.u(36), AC)
    # same lens as boot logo, but the blue core is off (dark grey)
    lens(c, cx, cy, c.u(44), BG, BG, (56, 56, 56), (40, 40, 40), (103, 103, 103))
    c.text(cx, int(c.h * 0.66), "Microscope", 46, (252, 252, 252))
    c.text(cx, int(c.h * 0.775), "Powering off", 17, (130, 130, 130), bold=False)
    return c.out()


if __name__ == "__main__":
    poweroff().resize((640, 480), Image.LANCZOS).save(sys.argv[1] if len(sys.argv) > 1 else "poweroff.png")
