#!/usr/bin/env python3
"""Builds the Teletype skin for the three SoloRack skin sizes.

  python3 make_skin.py <ShredsNCharades Skin dir> <output Skin dir>

* Teletype.png       the panel, drawn here in the style of the Shreds & Charades panels (no third-party art)
* TeletypeKnob.png   = knob_small_white.png (59 frames)   \
* TeletypeButton.png = black_button_tiny.png               } (c) Ammar Muqaddas, CC BY-SA 3.0 (see README)
* TeletypeLed.png    = led_small_yellow.png               /

Panel coordinates are SMALL-skin pixels (12 px per HP, 26 HP = 312 x 291) and must match Teletype.cpp.
"""
import os, shutil, sys
from PIL import Image, ImageDraw, ImageFont

SIZES = {"Small": 1.0, "Medium": 4.0 / 3.0, "Large": 2.0}
W, H, SS = 312, 291, 4
SCREEN = (14, 26, 298, 140)
TRIG_Y, TRIG_X0, TRIG_DX = 172, 20, 36
MID_Y, IN_X, PARAM_X, PAGE_X = 208, 20, 100, 190
LED_Y, OUT_Y, TR_X0, CV_X0, OUT_DX = 234, 258, 20, 164, 36
BOLD = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
REG = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
INK = (28, 28, 32)
WHITE = (240, 240, 240)


def font(path, px):
    return ImageFont.truetype(path, int(round(px)))


def text(d, xy, s, f, fill=INK):
    d.text(xy, s, font=f, fill=fill, anchor="mm")


def panel(scale):
    k = scale * SS
    w, h = round(W * scale), round(H * scale)
    img = Image.new("RGB", (w * SS, h * SS))
    d = ImageDraw.Draw(img)
    for y in range(h * SS):
        t = y / (h * SS)
        d.line([(0, y), (w * SS, y)], fill=(int(229 - 33 * t), int(229 - 35 * t), int(233 - 36 * t)))
    d.line([(0, 0), (0, h * SS)], fill=(240, 240, 243), width=SS)
    d.line([(w * SS - 1, 0), (w * SS - 1, h * SS)], fill=(150, 148, 152), width=SS)

    text(d, (W / 2 * k, 11 * k), "Teletype", font(BOLD, 11 * k))
    l, t, r, b = SCREEN
    d.rounded_rectangle([(l - 4) * k, (t - 4) * k, (r + 4) * k, (b + 4) * k], radius=3 * k, fill=(60, 62, 64))
    d.rectangle([l * k, t * k, r * k, b * k], fill=(16, 22, 18))        # the module draws the screen on top
    fh, fl = font(BOLD, 6 * k), font(BOLD, 6.5 * k)

    text(d, (W / 2 * k, 149 * k), "TRIGGER INPUTS  -  RUN SCRIPTS 1-8", fh)
    for i in range(8):
        text(d, ((TRIG_X0 + TRIG_DX * i) * k, (TRIG_Y - 14) * k), str(i + 1), fl)
    text(d, (IN_X * k, (MID_Y - 14) * k), "IN", fl)
    text(d, (PARAM_X * k, (MID_Y - 22) * k), "PARAM", fl)
    text(d, (PAGE_X * k, (MID_Y - 14) * k), "PAGE", fl)

    d.rounded_rectangle([6 * k, 222 * k, (W - 6) * k, 276 * k], radius=3 * k, fill=(104, 106, 108))
    text(d, ((TR_X0 + 1.5 * OUT_DX) * k, 229 * k), "TR", fh, WHITE)
    text(d, ((CV_X0 + 1.5 * OUT_DX) * k, 229 * k), "CV", fh, WHITE)
    for i in range(4):
        text(d, ((TR_X0 + OUT_DX * i) * k, (OUT_Y + 14) * k), "ABCD"[i], fl, WHITE)
        text(d, ((CV_X0 + OUT_DX * i) * k, (OUT_Y + 14) * k), "1234"[i], fl, WHITE)
    return img.resize((w, h), Image.LANCZOS)


def main(repo_skin, out):
    for name, sc in SIZES.items():
        f = os.path.join(out, name)
        os.makedirs(f, exist_ok=True)
        panel(sc).save(os.path.join(f, "Teletype.png"))
        shutil.copy(os.path.join(repo_skin, name, "knob_small_white.png"), os.path.join(f, "TeletypeKnob.png"))
        shutil.copy(os.path.join(repo_skin, name, "black_button_tiny.png"), os.path.join(f, "TeletypeButton.png"))
        shutil.copy(os.path.join(repo_skin, name, "led_small_yellow.png"), os.path.join(f, "TeletypeLed.png"))
        print("wrote", f)


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
