#!/usr/bin/env python3
"""Hand-built pixel-art props: every species' snack, the giraffe's acacia, the duck's
bread, and the cheetah's and duck's daydreams.

    .venv/bin/python tools/pixel_props.py            # writes img/<sp>/objects/*.png
    .venv/bin/python tools/pixel_props.py --preview out.png [role|species ...]

Each prop is drawn at its DEVICE size (the art fills the prop box minus the cut's
2 px margin exactly, so the cut's fit is a whole-number downscale and every pixel
survives), then saved 16x nearest-neighbour as the objects/ source that
`bun run cutparts <sp>` cuts like any other prop.

The style matches the generated art: one near-black outline around every part
(drawn in order, so a part on top gets its own outline), flat fills, one shade
along the lower-right edge and a small highlight on the upper-left.
"""
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
SCALE = 16
INK = (28, 22, 22)


class Sprite:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.rgb = np.zeros((h, w, 3), np.uint8)
        self.a = np.zeros((h, w), bool)
        yy, xx = np.mgrid[0:h, 0:w]
        self.x, self.y = xx + 0.5, yy + 0.5          # pixel centres

    # --- masks ------------------------------------------------------------
    def ellipse(self, cx, cy, rx, ry):
        return ((self.x - cx) / rx) ** 2 + ((self.y - cy) / ry) ** 2 <= 1.0

    def leaf(self, cx, cy, rx, ry, deg):
        """Ellipse rotated by deg (rx along the rotated axis)."""
        c, n = np.cos(np.radians(deg)), np.sin(np.radians(deg))
        u = (self.x - cx) * c + (self.y - cy) * n
        v = -(self.x - cx) * n + (self.y - cy) * c
        return (u / rx) ** 2 + (v / ry) ** 2 <= 1.0

    def poly(self, pts):
        im = Image.new("L", (self.w * 8, self.h * 8), 0)
        ImageDraw.Draw(im).polygon([(x * 8, y * 8) for x, y in pts], fill=255)
        m = np.array(im.resize((self.w, self.h), Image.BOX)) >= 128
        return m

    def capsule(self, x0, y0, x1, y1, r):
        """Thick line with round ends (pixel centres within r of the segment)."""
        dx, dy = x1 - x0, y1 - y0
        t = ((self.x - x0) * dx + (self.y - y0) * dy) / float(dx * dx + dy * dy)
        t = np.clip(t, 0, 1)
        return (self.x - (x0 + t * dx)) ** 2 + (self.y - (y0 + t * dy)) ** 2 <= r * r

    # --- paint ------------------------------------------------------------
    @staticmethod
    def _grow(m):
        g = m.copy()
        g[1:] |= m[:-1]; g[:-1] |= m[1:]; g[:, 1:] |= m[:, :-1]; g[:, :-1] |= m[:, 1:]
        return g

    @staticmethod
    def _shift(m, dx, dy):
        out = np.zeros_like(m)
        h, w = m.shape
        out[max(dy, 0):h + min(dy, 0), max(dx, 0):w + min(dx, 0)] = \
            m[max(-dy, 0):h + min(-dy, 0), max(-dx, 0):w + min(-dx, 0)]
        return out

    def part(self, m, fill, shade=None, depth=2, outline=True):
        """A part on top of what is there: its outline ring, its fill, and a
        shade band along its lower-right edge."""
        if outline:
            ring = self._grow(m) & ~m
            self.rgb[ring] = INK
            self.a |= ring
        self.rgb[m] = fill
        self.a |= m
        if shade is not None:
            inner = self._shift(m, -depth, -depth) & self._shift(m, 0, -depth) & self._shift(m, -depth, 0)
            s = m & ~inner
            self.rgb[s] = shade
        return m

    def px(self, pts, colour):
        for x, y in pts:
            self.rgb[y, x] = colour
            self.a[y, x] = True

    def line(self, x0, y0, x1, y1, colour):
        n = max(abs(x1 - x0), abs(y1 - y0)) + 1
        for i in range(n):
            t = i / max(n - 1, 1)
            self.px([(round(x0 + (x1 - x0) * t), round(y0 + (y1 - y0) * t))], colour)

    def image(self):
        out = np.zeros((self.h, self.w, 4), np.uint8)
        out[..., :3] = self.rgb
        out[..., 3] = np.where(self.a, 255, 0)
        return Image.fromarray(out)


# ---------------------------------------------------------------------------
# Snacks: 28 x 28 art (32 px prop box). Each one is a treat that reads at a
# glance and is clearly NOT the species' meal.

def apple():                     # panda: a red apple (the meal is bamboo)
    s = Sprite(28, 28)
    body = s.ellipse(9.6, 16.5, 8.6, 9.5) | s.ellipse(18.4, 16.5, 8.6, 9.5)
    body &= ~s.ellipse(14, 6.2, 2.6, 2.0)                       # the dip at the stem
    s.part(body, (226, 58, 62), shade=(176, 36, 52), depth=2)
    s.px([(6, 11), (7, 10), (8, 10), (5, 12), (5, 13), (6, 12)], (255, 170, 160))   # shine
    s.px([(7, 15)], (255, 170, 160))
    s.part(s.capsule(14.5, 7.5, 15.5, 2.5, 0.9), (124, 78, 40))                    # stem
    s.part(s.poly([(16.2, 5.6), (19.5, 2.3), (24.5, 2.0), (22.5, 5.6), (18.5, 7.0)]),
           (110, 190, 70), shade=(64, 140, 52), depth=1)                            # leaf
    s.line(17, 6, 22, 3, (64, 140, 52))
    return s


def strawberry():                # groundhog: a strawberry (the meal is clover)
    s = Sprite(28, 28)
    berry = s.ellipse(14, 12.5, 11.5, 8.0) | s.poly([(2.8, 13), (25.2, 13), (14, 27.2)])
    berry &= s.ellipse(14, 15.5, 12.8, 12.6) | (s.y < 15.5)
    s.part(berry, (234, 62, 72), shade=(184, 40, 60), depth=2)
    for x, y in [(8, 11), (13, 10), (18, 11), (6, 15), (11, 14), (16, 14), (21, 15),
                 (9, 18), (14, 18), (19, 18), (12, 22), (16, 22), (14, 25)]:
        s.px([(x, y)], (255, 222, 96))                                              # seeds
    s.px([(6, 10), (5, 11), (5, 12)], (255, 160, 160))                              # shine
    crown = (s.poly([(14, 2.0), (17.4, 6.4), (23.5, 4.6), (19.6, 8.6), (14, 9.4),
                     (8.4, 8.6), (4.5, 4.6), (10.6, 6.4)]))
    s.part(crown, (98, 184, 68), shade=(56, 130, 50), depth=1)
    s.part(s.capsule(14, 0.9, 14, 3.4, 0.8), (76, 150, 56))                         # stalk
    return s


def carrot():                    # giraffe: a carrot (the meal is acacia leaves)
    s = Sprite(28, 28)
    tip, top = np.array([0.4, 27.6]), np.array([18.0, 10.0])
    d = (top - tip) / np.linalg.norm(top - tip)
    nrm = np.array([-d[1], d[0]]) * 4.8
    root = s.poly([tuple(tip), tuple(top + nrm), tuple(top - nrm)]) | s.ellipse(top[0], top[1], 4.8, 4.8)
    s.part(root, (246, 140, 40), shade=(206, 94, 30), depth=2)
    for x0, y0, x1, y1 in [(12, 12, 14, 14), (8, 17, 10, 19), (15, 17, 16, 18), (5, 21, 6, 22)]:
        s.line(x0, y0, x1, y1, (206, 94, 30))                                       # ridges
    s.px([(15, 7), (14, 8), (13, 9), (12, 10)], (255, 196, 120))                    # shine
    for (x0, y0, x1, y1, r) in [(20.0, 8.0, 21.6, 1.6, 1.5), (20.6, 8.6, 25.2, 3.8, 1.5),
                                (21.0, 9.4, 25.4, 10.4, 1.4)]:
        s.part(s.capsule(x0, y0, x1, y1, r), (110, 190, 70))
    s.px([(21, 3), (24, 4), (25, 10)], (178, 222, 88))
    return s


def watermelon():                # flamingo: a watermelon slice (the meal is shrimp)
    s = Sprite(28, 22)
    disc = s.ellipse(14, 4.0, 13.4, 17.2) & (s.y > 4.0)
    s.part(disc, (86, 170, 72), shade=(50, 120, 56), depth=1)                       # rind
    s.part(s.ellipse(14, 4.0, 11.6, 15.0) & (s.y > 4.0), (236, 246, 214), outline=False)
    flesh = s.ellipse(14, 4.0, 10.6, 13.8) & (s.y > 4.0)
    s.part(flesh, (246, 84, 104), outline=False)
    s.rgb[3, 1:27][s.a[3, 1:27]] = INK
    top = (s.y > 3.0) & (s.y < 5.0) & s.ellipse(14, 4.0, 13.4, 17.2)
    s.rgb[top] = (255, 128, 140)                                                    # juicy top edge
    s.a |= top
    ring = Sprite._grow(top | disc) & ~(top | disc)
    s.rgb[ring] = INK
    s.a |= ring
    for x, y in [(8, 8), (14, 8), (20, 8), (11, 12), (17, 12), (14, 15)]:
        s.px([(x, y), (x, y + 1)], (44, 30, 34))                                    # seeds
    return s


def fish():                      # cheetah: a little fish (the meal is a steak)
    s = Sprite(28, 20)
    s.part(s.poly([(5.6, 10), (0.6, 3.4), (0.6, 16.6)]), (108, 168, 226), shade=(70, 120, 196), depth=1)  # tail
    body = s.ellipse(15.5, 10, 11.6, 7.6)
    s.part(body, (140, 200, 244), shade=(84, 140, 210), depth=2)
    belly = s.ellipse(16.5, 13.6, 8.2, 3.2) & body & (s.y > 11.5)
    s.rgb[belly & (s.rgb[..., 0] == 140)] = (222, 240, 252)
    s.part(s.poly([(12, 3.6), (17.5, 0.6), (20, 3.8)]), (108, 168, 226))          # back fin
    s.px([(21, 8), (22, 8), (21, 9), (22, 9)], INK)                                # eye
    s.px([(21, 8)], (255, 255, 255))
    s.line(18, 6, 18, 13, (84, 140, 210))                                           # gill
    s.px([(25, 11)], INK)                                                           # mouth
    s.px([(9, 6), (10, 5), (11, 5)], (255, 255, 255))                               # shine
    return s


def corn():                      # duck: a corn cob (the meal is bread)
    s = Sprite(20, 28)
    cob = s.ellipse(10, 11.5, 6.6, 10.8)
    s.part(cob, (255, 212, 72), shade=(226, 162, 40), depth=1)
    for y in range(3, 22, 3):                                                       # kernel rows
        row = cob & (s.y > y) & (s.y < y + 1)
        s.rgb[row] = (226, 162, 40)
    for x in (7, 10, 13):
        col = cob & (s.x > x) & (s.x < x + 1)
        s.rgb[col & (s.y < 20)] = (226, 162, 40)
    s.px([(5, 6), (5, 7), (5, 9)], (255, 244, 170))                                 # shine
    husk_l = s.poly([(10, 27.6), (1.0, 23.0), (0.6, 11.0), (5.0, 20.0), (10, 22.5)])
    husk_r = s.poly([(10, 27.6), (19.0, 23.0), (19.4, 11.0), (15.0, 20.0), (10, 22.5)])
    s.part(husk_l, (118, 196, 78), shade=(70, 146, 58), depth=1)
    s.part(husk_r, (118, 196, 78), shade=(70, 146, 58), depth=1)
    s.line(3, 15, 6, 22, (70, 146, 58))
    s.line(17, 15, 14, 22, (70, 146, 58))
    return s


def acacia():                    # giraffe's MEAL: a leafy acacia twig (36 x 36)
    s = Sprite(36, 36)
    bark, bark_d = (150, 102, 60), (104, 68, 40)
    leaf, dark, rib = (122, 194, 72), (70, 142, 56), (176, 226, 112)
    s.part(s.capsule(4, 33, 24, 10, 1.7), bark, shade=bark_d, depth=1)             # twig
    # pairs of leaves along the twig, a last one at the tip
    for t, side in [(0.25, 1), (0.25, -1), (0.5, 1), (0.5, -1), (0.75, 1), (0.75, -1)]:
        bx, by = 4 + 20 * t, 33 - 23 * t
        ang = -49 + side * 62                                                       # out from the twig
        a = np.radians(ang)
        cx, cy = bx + np.cos(a) * 6.2, by + np.sin(a) * 6.2
        s.part(s.leaf(cx, cy, 6.4, 2.9, ang), leaf, shade=dark, depth=1)
        s.line(round(bx + np.cos(a) * 2), round(by + np.sin(a) * 2),
               round(bx + np.cos(a) * 9), round(by + np.sin(a) * 9), rib)
    s.part(s.leaf(28.4, 6.0, 6.6, 3.0, -49), leaf, shade=dark, depth=1)
    s.line(25, 10, 31, 3, rib)
    s.part(s.capsule(4, 33, 22, 12, 1.7), bark, shade=bark_d, depth=1)             # twig on top
    return s


def bread():                     # duck's MEAL: a slice of bread (36 x 36)
    s = Sprite(36, 34)
    crust, crust_d = (206, 132, 56), (160, 92, 40)
    slice_ = (s.ellipse(10.5, 10.0, 9.6, 8.6) | s.ellipse(25.5, 10.0, 9.6, 8.6)
              | s.ellipse(18.0, 8.6, 9.0, 8.4) | s.poly([(3.0, 11), (33.0, 11), (31.6, 33.4), (4.4, 33.4)]))
    s.part(slice_, crust, shade=crust_d, depth=1)
    inner = slice_.copy()
    for _ in range(2):                                                              # 2 px of crust
        inner = Sprite._shift(inner, 1, 0) & Sprite._shift(inner, -1, 0) & \
                Sprite._shift(inner, 0, 1) & Sprite._shift(inner, 0, -1)
    s.rgb[inner] = (252, 228, 170)
    edge = inner & ~(Sprite._shift(inner, -1, -1) & Sprite._shift(inner, 0, -1) & Sprite._shift(inner, -1, 0))
    s.rgb[edge] = (238, 204, 136)                                                   # soft inner shade
    for x, y in [(11, 12), (22, 10), (17, 18), (26, 20), (10, 24), (20, 27), (27, 28)]:
        s.px([(x, y), (x + 1, y)], (226, 186, 118))                                 # air holes
    s.px([(7, 7), (8, 6), (9, 5), (10, 5)], (255, 196, 120))                        # crust shine
    return s


# ---------------------------------------------------------------------------
# Daydreams: 60 x 60 art (64 px prop box), happy wishes shown in the thought
# bubble. Never a hurt or knocked-out creature: the pet never dies.

def star_pts(cx, cy, r_out, r_in, n=5, rot=-90):
    pts = []
    for i in range(n * 2):
        r = r_out if i % 2 == 0 else r_in
        a = np.radians(rot + i * 180 / n)
        pts.append((cx + r * np.cos(a), cy + r * np.sin(a)))
    return pts


def happy_face(s, cx, cy, spread, blush=(255, 150, 160)):
    """Closed happy eyes (^ ^), a smile and blush, centred on (cx, cy)."""
    for ex in (cx - spread, cx + spread):
        s.px([(ex - 2, cy), (ex - 1, cy - 1), (ex, cy - 2), (ex + 1, cy - 1), (ex + 2, cy)], INK)
    s.px([(cx - 3, cy + 4), (cx - 2, cy + 5), (cx - 1, cy + 6), (cx, cy + 6), (cx + 1, cy + 5),
          (cx + 2, cy + 4)], INK)
    for bx in (cx - spread - 2, cx + spread + 1):
        s.px([(bx, cy + 3), (bx + 1, cy + 3), (bx + 2, cy + 3)], blush)


def yarn():                      # cheetah: a ball of yarn (it is a big cat)
    s = Sprite(60, 60)
    pink, pink_d, pink_dd = (244, 128, 160), (210, 86, 128), (178, 62, 106)
    ball = s.ellipse(26.5, 26.5, 26, 26)
    s.part(ball, pink, shade=pink_d, depth=3)

    def band(cx, cy, radii, clip):
        for r in radii:
            arc = s.ellipse(cx, cy, r, r) & ~s.ellipse(cx, cy, r - 1.25, r - 1.25)
            s.rgb[arc & ball & clip] = pink_dd
    # one set of strands sweeps across the ball, a second wraps the lower left
    band(64, -12, range(34, 80, 6), s.y > -1)
    cross = s.ellipse(-6, 58, 40, 40)
    s.rgb[cross & ball & ~Sprite._grow(cross & ~s.ellipse(-6, 58, 38.6, 38.6)) & ~s.ellipse(-6, 58, 38.6, 38.6)] = pink
    band(-6, 58, range(14, 40, 6), np.ones_like(ball))
    s.px([(13, 9), (12, 10), (11, 11), (10, 12), (9, 13), (14, 8), (15, 8)], (255, 214, 226))   # shine
    s.px([(8, 15), (8, 16)], (255, 214, 226))
    tail = np.zeros_like(ball)                                                      # the loose end
    for i in range(40):
        t = i / 39
        x = 46 + 13.5 * t
        y = 47 + 12.5 * t - 3.5 * np.sin(t * np.pi * 2)
        tail |= s.capsule(x, y, x + 0.3, y + 0.3, 1.0)
    s.part(tail & ~ball, pink_d)
    return s


def sun():                       # cheetah: a smiling sun (the plains are sunny)
    s = Sprite(60, 60)
    ray, ray_d = (255, 158, 40), (230, 110, 30)
    for i in range(8):
        a = np.radians(i * 45 - 90)
        tip = (30 + 29.4 * np.cos(a), 30 + 29.4 * np.sin(a))
        side = np.radians(i * 45 - 90 + 90)
        b1 = (30 + 17 * np.cos(a) + 6 * np.cos(side), 30 + 17 * np.sin(a) + 6 * np.sin(side))
        b2 = (30 + 17 * np.cos(a) - 6 * np.cos(side), 30 + 17 * np.sin(a) - 6 * np.sin(side))
        s.part(s.poly([tip, b1, b2]), ray, shade=ray_d, depth=1)
    s.part(s.ellipse(30, 30, 19.5, 19.5), (255, 224, 84), shade=(250, 194, 60), depth=2)
    s.px([(19, 18), (20, 17), (21, 16), (22, 15), (18, 19), (18, 20)], (255, 246, 196))   # shine
    happy_face(s, 30, 30, 7)
    return s


def medal():                     # cheetah: a gold medal (the fastest runner)
    s = Sprite(60, 60)
    s.part(s.poly([(12.5, 0.6), (24.5, 0.6), (33.5, 30), (25.5, 32)]), (84, 150, 236), shade=(56, 108, 200), depth=1)
    s.part(s.poly([(47.5, 0.6), (35.5, 0.6), (26.5, 30), (34.5, 32)]), (240, 84, 96), shade=(196, 56, 76), depth=1)
    s.line(18, 1, 28, 31, (176, 210, 250))                                          # ribbon stripes
    s.line(42, 1, 32, 31, (255, 170, 178))
    disc = s.ellipse(30, 42.5, 16.6, 16.6)
    s.part(disc, (255, 204, 64), shade=(222, 150, 40), depth=2)
    inner = s.ellipse(30, 42.5, 11.5, 11.5) & ~s.ellipse(30, 42.5, 10.4, 10.4)
    s.rgb[inner] = (222, 150, 40)
    s.part(s.poly(star_pts(30, 43, 8.6, 3.8)), (255, 240, 150), outline=False)
    star = s.poly(star_pts(30, 43, 8.6, 3.8))
    ring = Sprite._grow(star) & ~star
    s.rgb[ring & s.ellipse(30, 42.5, 10.3, 10.3)] = (200, 128, 36)
    s.px([(20, 35), (21, 34), (22, 33), (19, 36), (19, 37)], (255, 246, 196))       # shine
    return s


def lilypad():                   # duck: a lily pad with a pink water lily (the marsh)
    s = Sprite(60, 60)
    pad = s.ellipse(30, 44, 29.4, 15.4) & ~s.poly([(30, 44), (36, 60), (48, 60)])
    s.part(pad, (110, 190, 84), shade=(70, 146, 62), depth=2)
    for x1, y1 in [(6, 42), (12, 34), (24, 31), (40, 31), (52, 35), (55, 46), (18, 54)]:
        s.line(30, 44, x1, y1, (150, 214, 108))                                     # veins
    petal, petal_d, petal_l = (250, 160, 196), (222, 108, 156), (255, 214, 230)
    for ang in (-160, -20, -125, -55):                                              # back petals
        a = np.radians(ang)
        s.part(s.leaf(30 + 9 * np.cos(a), 30 + 9 * np.sin(a), 10.5, 5.2, ang), petal, shade=petal_d, depth=1)
    s.part(s.leaf(30, 18.5, 10.5, 5.8, -90), petal, shade=petal_d, depth=1)          # front petals
    for ang in (-140, -40):
        a = np.radians(ang)
        s.part(s.leaf(30 + 6 * np.cos(a), 33 + 6 * np.sin(a), 9.5, 5.4, ang), petal, shade=petal_d, depth=1)
    s.part(s.leaf(30, 34, 7.5, 5.0, 0), petal_l, shade=petal, depth=1)
    s.part(s.ellipse(30, 29, 3.6, 3.0), (255, 214, 72), shade=(236, 168, 40), depth=1)  # heart
    s.px([(29, 28)], (255, 248, 200))
    s.px([(27, 12), (27, 13), (28, 11)], petal_l)                                    # shine
    return s


PROPS = [
    ("panda",     "snack", apple),
    ("groundhog", "snack", strawberry),
    ("giraffe",   "snack", carrot),
    ("flamingo",  "snack", watermelon),
    ("cheetah",   "snack", fish),
    ("duck",      "snack", corn),
    ("giraffe",   "food",  acacia),
    ("duck",      "food",  bread),
    ("cheetah",   "dream1", yarn),
    ("cheetah",   "dream2", sun),
    ("cheetah",   "dream3", medal),
    ("duck",      "dream1", lilypad),
]

# The prop box each role is cut into (tools/parts/<sp>.toml); the art must fill
# it minus the 2 px margin exactly so the cut is a whole-number downscale.
BOX = {"snack": 32, "food": 40}


def box_for(role):
    return 64 if role.startswith("dream") else BOX[role]


def check(sp, role, s):
    ys, xs = np.nonzero(s.a)
    w, h = xs.max() - xs.min() + 1, ys.max() - ys.min() + 1
    if max(w, h) != box_for(role) - 4:
        print(f"  WARNING {sp} {role}: art is {w}x{h}, needs a {box_for(role) - 4} px side "
              f"or the cut resamples it")


def main(argv):
    if len(argv) > 2 and argv[1] == "--preview":
        Z = 4
        only = argv[3:]
        ims = []
        for sp, role, fn in PROPS:
            if only and role not in only and sp not in only:
                continue
            spr = fn()
            check(sp, role, spr)
            ims.append((sp, role, spr.image()))
        W = sum(im.width * Z + 16 for _, _, im in ims) + 16
        sheet = Image.new("RGB", (W, 60 * Z + 48), (126, 190, 230))
        d = ImageDraw.Draw(sheet)
        x = 16
        for sp, role, im in ims:
            big = im.resize((im.width * Z, im.height * Z), Image.NEAREST)
            sheet.paste(big, (x, 16), big)
            d.text((x, 60 * Z + 26), f"{sp} {role}", fill=(0, 0, 0))
            x += big.width + 16
        sheet.save(argv[2])
        return
    for sp, role, fn in PROPS:
        spr = fn()
        check(sp, role, spr)
        im = spr.image()
        out = ROOT / "img" / sp / "objects" / f"{role}.png"
        im.resize((im.width * SCALE, im.height * SCALE), Image.NEAREST).save(out)
        print(f"  {out.relative_to(ROOT)}  {im.width}x{im.height} (x{SCALE})")


if __name__ == "__main__":
    main(sys.argv)
