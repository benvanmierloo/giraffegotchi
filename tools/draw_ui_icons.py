#!/usr/bin/env python3
"""Draw the candy UI icon sources into img/ui/*.png (candy-redesign D6).

  bun run icons:draw      # = .venv/bin/python tools/draw_ui_icons.py

The sources are hand-drawn with Pillow at 4x the target size (anti-aliased by the
LANCZOS downscale in tools/ui_icons.py). Deterministic: a re-run on unchanged code
rewrites byte-identical PNGs. Edit a shape here (or replace a PNG in img/ui/ with
your own art at 4x size) and run `bun run icons` to regenerate src/ui/icons.{c,h}.

Sizes (target px; the PNG here is 4x): actions + context 20, hearts 8, particles 12,
cake 40x42, pumpkin 26x22. The four need icons (10 / 16 px) are made from the
bowl / drop / ball / soap sources by ui_icons.py, and so are the four 40 px wish
icons (books-tricks-wishes D9) from glass / ball / soap / medicine.
"""
import math
import os
import sys

from PIL import Image, ImageDraw

K = 4
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "img", "ui")

INK = (0x4A, 0x25, 0x40, 255)
PINK = (0xFF, 0x4F, 0x9A, 255)
PINK_D = (0xC2, 0x2E, 0x72, 255)
PINK_L = (0xFF, 0xB3, 0xD9, 255)
WHITE = (255, 255, 255, 255)
CREAM = (0xFF, 0xF4, 0xDC, 255)
SUN = (0xFF, 0xC8, 0x2E, 255)
SUN_D = (0xD9, 0x96, 0x0A, 255)
ORANGE = (0xFF, 0x8A, 0x3D, 255)
ORANGE_D = (0xC2, 0x58, 0x14, 255)
BLUE = (0x4A, 0xA8, 0xE8, 255)
BLUE_D = (0x2A, 0x78, 0xB8, 255)
BLUE_L = (0xC4, 0xE8, 0xFF, 255)
GREEN = (0x4C, 0xC0, 0x7A, 255)
GREEN_D = (0x1B, 0x7A, 0x51, 255)
BROWN = (0x9A, 0x5C, 0x2E, 255)
BROWN_D = (0x6B, 0x3A, 0x1A, 255)
LAV = (0xB0, 0x8C, 0xF0, 255)
RED = (0xE8, 0x3E, 0x4E, 255)


def canvas(w, h):
    im = Image.new("RGBA", (w * K, h * K), (0, 0, 0, 0))
    return im, ImageDraw.Draw(im)


def S(*pts):
    return [(x * K, y * K) for x, y in pts]


def box(x0, y0, x1, y1):
    return [x0 * K, y0 * K, x1 * K, y1 * K]


def circle(d, cx, cy, r, fill, outline=None, w=0.8):
    d.ellipse(box(cx - r, cy - r, cx + r, cy + r), fill=fill, outline=outline, width=int(w * K) if outline else 0)


def poly(d, pts, fill, outline=None, w=0.8):
    d.polygon(S(*pts), fill=fill)
    if outline:
        d.line(S(*pts, pts[0]), fill=outline, width=int(w * K), joint="curve")


def save(im, name):
    os.makedirs(OUT, exist_ok=True)
    im.save(os.path.join(OUT, name + ".png"), optimize=True)


def heart_pts(cx, cy, s, n=40):
    """Parametric heart, width ~2s, centred at (cx, cy)."""
    pts = []
    for i in range(n):
        t = 2 * math.pi * i / n
        x = 16 * math.sin(t) ** 3
        y = 13 * math.cos(t) - 5 * math.cos(2 * t) - 2 * math.cos(3 * t) - math.cos(4 * t)
        pts.append((cx + x * s / 17.0, cy - y * s / 17.0))
    return pts


# ----------------------------------------------------------------- actions (20 px)
def bowl():
    im, d = canvas(20, 20)
    for cx, cy in [(6.5, 8.5), (10, 6.2), (13.5, 8.5), (8.3, 10)]:
        circle(d, cx, cy, 2.6, ORANGE, ORANGE_D, 0.7)
    d.pieslice(box(1.5, 2.5, 18.5, 19), 0, 180, fill=PINK, outline=PINK_D, width=int(0.8 * K))
    d.rounded_rectangle(box(0.8, 10.6, 19.2, 13.0), radius=1.2 * K, fill=PINK_L, outline=PINK_D, width=int(0.7 * K))
    circle(d, 6.2, 15.2, 1.0, WHITE)
    save(im, "bowl")


def drop():
    im, d = canvas(20, 20)
    poly(d, [(10, 1.2), (4.3, 10.2), (15.7, 10.2)], BLUE)
    circle(d, 10, 13, 6.2, BLUE)
    d.line(S((10, 1.2), (4.3, 10.2)), fill=BLUE_D, width=int(0.8 * K))
    d.line(S((10, 1.2), (15.7, 10.2)), fill=BLUE_D, width=int(0.8 * K))
    d.arc(box(3.8, 6.8, 16.2, 19.2), 20, 160, fill=BLUE_D, width=int(0.9 * K))
    d.ellipse(box(6.2, 11.2, 8.4, 14.6), fill=WHITE)
    save(im, "drop")


def ball():
    im, d = canvas(20, 20)
    circle(d, 10, 10, 8.6, PINK, None)
    stripes, sd = canvas(20, 20)   # decoration, clipped to the ball below
    sd.line(S((10, 1.0), (10, 19.0)), fill=WHITE, width=int(1.1 * K))
    sd.arc(box(-6, 1, 6, 19), 300, 60, fill=WHITE, width=int(1.1 * K))
    sd.arc(box(14, 1, 26, 19), 120, 240, fill=WHITE, width=int(1.1 * K))
    clip = Image.new("L", im.size, 0)
    ImageDraw.Draw(clip).ellipse(box(1.4, 1.4, 18.6, 18.6), fill=255)
    im.paste(stripes, (0, 0), Image.composite(stripes.getchannel("A"), Image.new("L", im.size, 0), clip))
    d.ellipse(box(1.4, 1.4, 18.6, 18.6), outline=PINK_D, width=int(0.9 * K))
    d.ellipse(box(5.2, 4.2, 8.2, 7.2), fill=(255, 255, 255, 170))
    save(im, "ball")


def soap():
    im, d = canvas(20, 20)
    for cx, cy, r in [(7.2, 12.2, 5.6), (14.2, 6.6, 4.0), (15.2, 14.8, 2.8)]:
        circle(d, cx, cy, r, BLUE_L, BLUE, 0.8)
        d.ellipse(box(cx - r * 0.62, cy - r * 0.62, cx - r * 0.12, cy - r * 0.12), fill=WHITE)
    save(im, "soap")


def glass():
    """A candy tumbler of water with a striped straw: the 'thirsty' wish picture (drawn as the
    20 px source, shown at 40 px as wish_glass). Same read as src/ui/drink.cpp: a wide rim, a body
    tapering to a thick base, water below a lighter surface, a shine, and a striped straw that bends."""
    im, d = canvas(20, 20)
    body = [(3.4, 4.2), (14.6, 4.2), (13.4, 18.6), (4.6, 18.6)]
    mask = Image.new("L", im.size, 0)
    ImageDraw.Draw(mask).polygon(S(*body), fill=255)

    inner = Image.new("RGBA", im.size, (0, 0, 0, 0))     # glass tint, water and base, clipped to the body
    idr = ImageDraw.Draw(inner)
    idr.rectangle(box(0, 0, 20, 20), fill=(0xE6, 0xF6, 0xFF, 255))      # empty glass
    idr.rectangle(box(0, 8.2, 20, 20), fill=BLUE)                        # water
    idr.rectangle(box(0, 8.2, 20, 9.7), fill=(0x9A, 0xD8, 0xFF, 255))    # lighter surface
    idr.rectangle(box(0, 16.0, 20, 20), fill=BLUE_L)                     # thick glass base
    idr.line(S((0, 16.0), (20, 16.0)), fill=BLUE_D, width=int(0.5 * K))
    im.paste(inner, (0, 0), mask)

    d.line(S(*body, body[0]), fill=BLUE_D, width=int(0.9 * K), joint="curve")   # outline
    d.rounded_rectangle(box(2.6, 3.3, 15.4, 4.9), radius=0.8 * K, fill=WHITE, outline=BLUE_D, width=int(0.8 * K))  # rim
    d.rounded_rectangle(box(4.9, 6.4, 6.0, 14.6), radius=0.55 * K, fill=WHITE)  # shine
    d.ellipse(box(6.6, 10.6, 7.7, 11.7), fill=(255, 255, 255, 190))             # bubble

    path = [(10.2, 14.2), (11.6, 2.7), (14.8, 2.7)]     # straw: up through the water, over the rim, bends
    d.line(S(*path), fill=PINK_D, width=int(2.3 * K), joint="curve")      # dark edge
    for p in path:
        circle(d, p[0], p[1], 1.15, PINK_D)
    d.line(S(*path), fill=PINK, width=int(1.5 * K), joint="curve")
    for p in path:
        circle(d, p[0], p[1], 0.75, PINK)
    (x0, y0), (x1, y1) = path[0], path[1]
    for t in (0.22, 0.52, 0.82):                                           # white stripes on the upright
        a = (x0 + (x1 - x0) * t, y0 + (y1 - y0) * t)
        b = (x0 + (x1 - x0) * (t + 0.12), y0 + (y1 - y0) * (t + 0.12))
        d.line(S(a, b), fill=WHITE, width=int(1.5 * K))
    # centre the whole picture (the bent straw widens the right side)
    shifted = Image.new("RGBA", im.size, (0, 0, 0, 0))
    shifted.paste(im, (int(1.2 * K), -1))
    im = shifted
    save(im, "glass")


def book():
    im, d = canvas(20, 20)
    poly(d, [(0.8, 4.2), (10, 5.8), (19.2, 4.2), (19.2, 17.2), (10, 18.8), (0.8, 17.2)], PINK, PINK_D)
    poly(d, [(2.2, 3.6), (10, 5.4), (10, 16.8), (2.2, 15.0)], CREAM, BROWN)
    poly(d, [(17.8, 3.6), (10, 5.4), (10, 16.8), (17.8, 15.0)], CREAM, BROWN)
    for i in range(3):
        y = 7.0 + i * 2.4
        d.line(S((3.6, y - 0.2), (8.4, y + 0.9)), fill=(0xC9, 0xA8, 0x86, 255), width=int(0.7 * K))
        d.line(S((16.4, y - 0.2), (11.6, y + 0.9)), fill=(0xC9, 0xA8, 0x86, 255), width=int(0.7 * K))
    d.line(S((10, 5.4), (10, 16.8)), fill=BROWN, width=int(0.8 * K))
    save(im, "book")


# ----------------------------------------------------------------- context actions (20 px)
def house():
    im, d = canvas(20, 20)
    poly(d, [(4, 9.5), (16, 9.5), (16, 18), (4, 18)], (0xFF, 0xE6, 0xA8, 255), BROWN)
    poly(d, [(10, 1.6), (1.2, 10.2), (18.8, 10.2)], PINK, PINK_D)
    d.rounded_rectangle(box(8.2, 12.6, 11.8, 18), radius=1.2 * K, fill=BROWN, outline=BROWN_D, width=int(0.5 * K))
    d.rectangle(box(5.2, 11.6, 7.4, 13.8), fill=BLUE_L, outline=BROWN, width=int(0.5 * K))
    d.rectangle(box(12.6, 11.6, 14.8, 13.8), fill=BLUE_L, outline=BROWN, width=int(0.5 * K))
    save(im, "house")


def medicine():
    big, d = canvas(20, 20)
    cap = Image.new("RGBA", (20 * K, 20 * K), (0, 0, 0, 0))
    cd = ImageDraw.Draw(cap)
    cd.rounded_rectangle(box(1.5, 6.4, 18.5, 13.6), radius=3.6 * K, fill=WHITE)
    cd.rounded_rectangle(box(1.5, 6.4, 10, 13.6), radius=3.6 * K, fill=RED)
    cd.rectangle(box(6, 6.4, 10, 13.6), fill=RED)
    cd.rounded_rectangle(box(1.5, 6.4, 18.5, 13.6), radius=3.6 * K, outline=(0x8A, 0x20, 0x34, 255), width=int(0.8 * K))
    cd.line(S((10, 6.6), (10, 13.4)), fill=(0x8A, 0x20, 0x34, 255), width=int(0.6 * K))
    cd.line(S((4.4, 8.2), (8, 8.2)), fill=(255, 255, 255, 150), width=int(0.8 * K))
    cap = cap.rotate(40, resample=Image.BICUBIC)
    big.alpha_composite(cap)
    save(big, "medicine")


def moon():
    im, d = canvas(20, 20)
    m = Image.new("L", im.size, 0)
    md = ImageDraw.Draw(m)
    md.ellipse(box(2, 2, 18, 18), fill=255)
    md.ellipse(box(6.2, -0.6, 21.2, 14.4), fill=0)
    fill = Image.new("RGBA", im.size, SUN)
    im.paste(fill, (0, 0), m)
    d.arc(box(2, 2, 18, 18), 100, 260, fill=SUN_D, width=int(0.9 * K))
    poly(d, [(15.6, 11.6), (16.2, 13.4), (18, 13.6), (16.6, 14.7), (17, 16.6), (15.6, 15.5), (14.2, 16.6), (14.6, 14.7), (13.2, 13.6), (15, 13.4)], SUN, SUN_D, 0.4)
    save(im, "moon")


def gear():
    """Grown-ups' settings gear for the picker (white on the deep-pink button)."""
    im, d = canvas(20, 20)
    cx = cy = 10
    for i in range(8):
        a = math.radians(i * 45)
        ca, sa = math.cos(a), math.sin(a)
        px, py = -sa, ca
        pts = [(cx + ca * 5.5 + px * 1.9, cy + sa * 5.5 + py * 1.9), (cx + ca * 9 + px * 1.5, cy + sa * 9 + py * 1.5),
               (cx + ca * 9 - px * 1.5, cy + sa * 9 - py * 1.5), (cx + ca * 5.5 - px * 1.9, cy + sa * 5.5 - py * 1.9)]
        poly(d, pts, WHITE)
    circle(d, cx, cy, 6.6, WHITE)
    circle(d, cx, cy, 2.6, PINK_D)
    save(im, "gear")


def treat():
    im, d = canvas(20, 20)
    poly(d, [(5.2, 10), (0.8, 5.2), (0.8, 14.8)], PINK_L, PINK_D, 0.7)
    poly(d, [(14.8, 10), (19.2, 5.2), (19.2, 14.8)], PINK_L, PINK_D, 0.7)
    circle(d, 10, 10, 6.2, PINK, PINK_D, 0.9)
    d.arc(box(4.2, 4.2, 15.8, 15.8), 200, 330, fill=WHITE, width=int(1.0 * K))
    d.line(S((7, 5.4), (13, 14.6)), fill=(255, 255, 255, 190), width=int(1.1 * K))
    circle(d, 7.6, 7.2, 1.0, WHITE)
    save(im, "treat")


# ----------------------------------------------------------------- hearts (8 px)
def hearts():
    im, d = canvas(8, 8)
    pts = heart_pts(4, 4.2, 3.9)
    d.polygon(S(*pts), fill=PINK, outline=PINK_D)
    d.ellipse(box(1.6, 1.6, 2.8, 2.8), fill=(255, 255, 255, 200))
    save(im, "heart_full")
    im, d = canvas(8, 8)
    d.polygon(S(*pts), fill=(0xFF, 0xB3, 0xD9, 90))
    d.line(S(*pts, pts[0]), fill=(0xFF, 0x4F, 0x9A, 170), width=int(0.55 * K), joint="curve")
    save(im, "heart_empty")


# ----------------------------------------------------------------- particles (12 px)
def particles():
    im, d = canvas(12, 12)
    d.polygon(S(*heart_pts(6, 6.4, 5.6)), fill=PINK, outline=PINK_D)
    d.ellipse(box(3.2, 3.0, 4.8, 4.6), fill=(255, 255, 255, 210))
    save(im, "p_heart")

    im, d = canvas(12, 12)
    pts = []
    for i in range(10):
        a = -math.pi / 2 + i * math.pi / 5
        r = 5.6 if i % 2 == 0 else 2.4
        pts.append((6 + r * math.cos(a), 6.4 + r * math.sin(a)))
    poly(d, pts, SUN, SUN_D, 0.5)
    save(im, "p_star")

    im, d = canvas(12, 12)
    pts = []
    for i in range(8):
        a = -math.pi / 2 + i * math.pi / 4
        r = 5.6 if i % 2 == 0 else 1.3
        pts.append((6 + r * math.cos(a), 6 + r * math.sin(a)))
    poly(d, pts, (255, 246, 190, 255), (255, 214, 90, 255), 0.4)
    save(im, "p_spark")

    im, d = canvas(12, 12)
    for a in (0, 60, 120):
        r = math.radians(a)
        d.line(S((6 - 5.2 * math.cos(r), 6 - 5.2 * math.sin(r)), (6 + 5.2 * math.cos(r), 6 + 5.2 * math.sin(r))),
               fill=WHITE, width=int(1.0 * K))
    circle(d, 6, 6, 1.2, WHITE)
    save(im, "p_flake")

    im, d = canvas(12, 12)
    petal = Image.new("RGBA", (12 * K, 12 * K), (0, 0, 0, 0))
    pd = ImageDraw.Draw(petal)
    pd.ellipse(box(3.4, 1.0, 8.6, 11.0), fill=PINK_L, outline=(0xF0, 0x7A, 0xB4, 255), width=int(0.5 * K))
    petal = petal.rotate(35, resample=Image.BICUBIC)
    im.alpha_composite(petal)
    save(im, "p_petal")

    im, d = canvas(12, 12)
    leaf = Image.new("RGBA", (12 * K, 12 * K), (0, 0, 0, 0))
    ld = ImageDraw.Draw(leaf)
    ld.ellipse(box(3.2, 0.8, 8.8, 11.2), fill=(0xE8, 0x7A, 0x2E, 255), outline=(0xA8, 0x4A, 0x14, 255), width=int(0.5 * K))
    ld.line(S((6, 1.6), (6, 10.4)), fill=(0xA8, 0x4A, 0x14, 255), width=int(0.5 * K))
    leaf = leaf.rotate(-30, resample=Image.BICUBIC)
    im.alpha_composite(leaf)
    save(im, "p_leaf")


# ----------------------------------------------------------------- props
def cake():
    im, d = canvas(40, 42)
    d.rounded_rectangle(box(3, 27, 37, 40), radius=2.5 * K, fill=PINK_L, outline=PINK_D, width=int(0.9 * K))
    d.rounded_rectangle(box(8, 15, 32, 28), radius=2.5 * K, fill=(0xFF, 0xE6, 0xA8, 255), outline=SUN_D, width=int(0.9 * K))
    for x in range(8, 33, 4):   # icing drips
        circle(d, x + 2, 28.2, 2.2, WHITE, None)
    d.rectangle(box(8, 23.5, 32, 27.5), fill=WHITE)
    for x in range(4, 37, 5):
        circle(d, x + 2, 33.5, 1.1, PINK)
    for cx in (13, 20, 27):
        d.rounded_rectangle(box(cx - 1.4, 8, cx + 1.4, 16), radius=0.6 * K, fill=(0xB0, 0xDC, 0xFF, 255), outline=BLUE_D, width=int(0.5 * K))
        d.ellipse(box(cx - 1.7, 2.6, cx + 1.7, 8.4), fill=SUN, outline=ORANGE, width=int(0.5 * K))
    save(im, "cake")


def pumpkin():
    im, d = canvas(26, 22)
    for cx, w in [(6.5, 5.5), (19.5, 5.5), (10, 7.4), (16, 7.4)]:
        d.ellipse(box(cx - w, 5, cx + w, 20.5), fill=ORANGE, outline=ORANGE_D, width=int(0.8 * K))
    d.ellipse(box(7.4, 4.4, 18.6, 20.6), fill=(0xFF, 0x9A, 0x4E, 255), outline=ORANGE_D, width=int(0.8 * K))
    d.line(S((13, 5.4), (13, 20)), fill=ORANGE_D, width=int(0.6 * K))
    d.rounded_rectangle(box(11.6, 1.4, 14.6, 6.2), radius=1.0 * K, fill=GREEN, outline=GREEN_D, width=int(0.6 * K))
    save(im, "pumpkin")


def main():
    for f in (bowl, drop, ball, soap, glass, book, house, medicine, moon, gear, treat, hearts, particles, cake, pumpkin):
        f()
    print("wrote img/ui/*.png (4x sources)")


if __name__ == "__main__":
    sys.exit(main())
