#!/usr/bin/env python3
"""Builds the Tonic skin for the three SoloRack skin sizes.

  python3 make_skin.py <ShredsNCharades Skin dir> <output Skin dir>

* Tonic.png (the panel) is drawn here, in the style of the Shreds & Charades panels.
* TonicKnob.png   = 19 evenly spaced frames of Shreds & Charades knob_small_white.png
* TonicButton.png = black_button_tiny.png  (copied)
* TonicLed.png    = led_small_yellow.png   (copied)
The three copied/derived widget graphics are (c) Ammar Muqaddas, CC BY-SA 3.0 (see README).

Panel coordinates are SMALL-skin pixels (12 px per HP, 291 px tall) and must match Tonic.cpp.
"""
import math, os, shutil, sys
from PIL import Image, ImageDraw, ImageFont

SIZES = {"Small": 1.0, "Medium": 4.0 / 3.0, "Large": 2.0}
FRAME_H = {"Small": 50, "Medium": 67, "Large": 100}      # one frame of knob_small_*.png (59 frames)
W, H, SS = 72, 291, 4

COL_IN, COL_LED, COL_BTN = 17, 36, 56
KNOB_X, KNOB_Y, KNOB_R = 36, 56, 21.5
ROW_Y = [100 + 24 * i for i in range(6)]
OUT_Y = 262
LABELS = ["SET", "+16", "+8", "+4", "+2", "-1"]

BOLD = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
REG = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
INK = (28, 28, 32)


def font(path, px):
    return ImageFont.truetype(path, int(round(px)))


def text(d, xy, s, f, fill=INK):
    d.text(xy, s, font=f, fill=fill, anchor="mm")


def panel(scale):
    k = scale * SS
    w, h = round(W * scale), round(H * scale)
    img = Image.new("RGB", (w * SS, h * SS))
    d = ImageDraw.Draw(img)
    for y in range(h * SS):                                   # silver, slightly cool, darker at the bottom
        t = y / (h * SS)
        d.line([(0, y), (w * SS, y)], fill=(int(229 - 33 * t), int(229 - 35 * t), int(233 - 36 * t)))
    d.line([(0, 0), (0, h * SS)], fill=(240, 240, 243), width=SS)             # edge bevels
    d.line([(w * SS - 1, 0), (w * SS - 1, h * SS)], fill=(150, 148, 152), width=SS)

    text(d, (W / 2 * k, 14 * k), "Tonic", font(BOLD, 11 * k))
    text(d, (W / 2 * k, 25 * k), "Semitone adder", font(REG, 5.2 * k))

    cx, cy = KNOB_X * k, KNOB_Y * k                           # 19-step scale around the knob
    for i in range(19):
        a = math.radians(-135 + 270 * i / 18 - 90)
        r0, r1 = (KNOB_R + 2.5) * k, (KNOB_R + (6 if i % 6 == 0 else 4.2)) * k
        d.line([(cx + r0 * math.cos(a), cy + r0 * math.sin(a)), (cx + r1 * math.cos(a), cy + r1 * math.sin(a))],
               fill=INK, width=max(1, int((1.2 if i % 6 == 0 else 0.7) * k)))
    f6 = font(REG, 6 * k)
    text(d, (13 * k, 80 * k), "-6", f6)
    text(d, ((W - 13) * k, 80 * k), "12", f6)
    text(d, (W / 2 * k, 83 * k), "OFFSET", font(BOLD, 6 * k))

    fh = font(BOLD, 6 * k)
    text(d, (COL_IN * k, 90 * k), "IN", fh)
    text(d, (COL_BTN * k, 90 * k), "BTN", fh)
    fl = font(BOLD, 6.5 * k)
    for y, s in zip(ROW_Y, LABELS):
        text(d, (COL_LED * k, (y + 10.5) * k), s, fl)

    # dark output block with white labels (as on the Shreds & Charades panels)
    d.rounded_rectangle([6 * k, 238 * k, (W - 6) * k, 276 * k], radius=3 * k, fill=(104, 106, 108))
    text(d, (COL_IN * k, 245 * k), "GATE", fh, (240, 240, 240))
    text(d, (COL_BTN * k, 245 * k), "CV", fh, (240, 240, 240))
    return img.resize((w, h), Image.LANCZOS)


def knob_19(src, size):
    strip = Image.open(src).convert("RGBA")
    fh = FRAME_H[size]
    assert strip.height == 59 * fh, (src, strip.size)
    out = Image.new("RGBA", (strip.width, 19 * fh), (0, 0, 0, 0))
    for i in range(19):
        j = round(i * 58 / 18)
        out.paste(strip.crop((0, j * fh, strip.width, (j + 1) * fh)), (0, i * fh))
    return out


def main(repo_skin, out):
    for name, sc in SIZES.items():
        f = os.path.join(out, name)
        os.makedirs(f, exist_ok=True)
        panel(sc).save(os.path.join(f, "Tonic.png"))
        knob_19(os.path.join(repo_skin, name, "knob_small_white.png"), name).save(os.path.join(f, "TonicKnob.png"))
        shutil.copy(os.path.join(repo_skin, name, "black_button_tiny.png"), os.path.join(f, "TonicButton.png"))
        shutil.copy(os.path.join(repo_skin, name, "led_small_yellow.png"), os.path.join(f, "TonicLed.png"))
        print("wrote", f)


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
