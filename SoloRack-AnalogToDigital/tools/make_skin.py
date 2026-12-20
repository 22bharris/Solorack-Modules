#!/usr/bin/env python3
"""Builds the AnalogToDigital skin for the three SoloRack skin sizes.

  python3 make_skin.py <ShredsNCharades Skin dir> <output Skin dir> [--preview preview.png]

* AnalogToDigital.png  panel drawn here (Shreds & Charades-like style, no VCV/HetrickCV artwork)
* ...Knob/Button/Led.png  = knob_small_white / black_button_tiny / led_small_yellow, (c) Ammar Muqaddas, CC BY-SA 3.0
Coordinates are SMALL-skin pixels (12 HP = 144 x 291) and must match AnalogToDigital.cpp.
"""
import os, shutil, sys
from PIL import Image, ImageDraw, ImageFont

SIZES = {"Small": 1.0, "Medium": 4.0 / 3.0, "Large": 2.0}
W, H, SS = 144, 291, 4
COL_L, COL_LED = 22, 42
IN_Y, SCALE_Y, OFFSET_Y, MODE_Y, RECT_Y, SYNC_Y = 44, 96, 150, 196, 244, 275
OUT_X, BITLED_X, OUT_Y0, OUT_DY = 122, 98, 32, 30
BOLD = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
REG = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
INK = (28, 28, 32)
WHITE = (240, 240, 240)


def font(p, px): return ImageFont.truetype(p, int(round(px)))
def text(d, xy, s, f, fill=INK, anchor="mm"): d.text(xy, s, font=f, fill=fill, anchor=anchor)


def panel(scale):
    k = scale * SS
    w, h = round(W * scale), round(H * scale)
    img = Image.new("RGB", (w * SS, h * SS)); d = ImageDraw.Draw(img)
    for y in range(h * SS):
        t = y / (h * SS)
        d.line([(0, y), (w * SS, y)], fill=(int(229 - 33 * t), int(229 - 35 * t), int(233 - 36 * t)))
    d.line([(0, 0), (0, h * SS)], fill=(240, 240, 243), width=SS)
    d.line([(w * SS - 1, 0), (w * SS - 1, h * SS)], fill=(150, 148, 152), width=SS)
    fh, fl, fs = font(BOLD, 6.2 * k), font(BOLD, 6.5 * k), font(REG, 5.2 * k)
    text(d, (W / 2 * k, 10 * k), "Analog to Digital", font(BOLD, 7 * k))
    text(d, (COL_L * k, (IN_Y - 18) * k), "IN", fh)
    text(d, (COL_L * k, (SCALE_Y - 27) * k), "SCALE", fh)
    text(d, (COL_L * k, (OFFSET_Y - 27) * k), "OFFSET", fh)
    for y, nm, labs in ((MODE_Y, "MODE", ("UNI8", "BOFF", "BSIG")), (RECT_Y, "RECT", ("NONE", "HALF", "FULL"))):
        text(d, (COL_L * k, (y - 18) * k), nm, fh)
        for i, s in enumerate(labs):
            text(d, ((COL_LED + 9) * k, (y - 14 + 14 * i) * k), s, fs, anchor="lm")
    text(d, (COL_L * k, (SYNC_Y - 17) * k), "SYNC", fh)
    # dark output block
    d.rounded_rectangle([72 * k, 14 * k, (W - 5) * k, 250 * k], radius=3 * k, fill=(104, 106, 108))
    for i in range(8):
        text(d, ((BITLED_X - 14) * k, (OUT_Y0 + OUT_DY * i) * k), str(i + 1), fl, WHITE, "mm")
    text(d, (OUT_X * k, 20 * k), "BITS", fh, WHITE)
    return img.resize((w, h), Image.LANCZOS)


def main(repo_skin, out):
    for name, sc in SIZES.items():
        f = os.path.join(out, name); os.makedirs(f, exist_ok=True)
        panel(sc).save(os.path.join(f, "AnalogToDigital.png"))
        for dst, src in (("Knob", "knob_small_white"), ("Button", "black_button_tiny"), ("Led", "led_small_yellow")):
            shutil.copy(os.path.join(repo_skin, name, src + ".png"), os.path.join(f, "AnalogToDigital%s.png" % dst))
        print("wrote", f)


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
