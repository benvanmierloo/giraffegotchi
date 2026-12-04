#!/usr/bin/env python3
"""Cut a species' pixel-art poses into rig parts (openspec pet-parts-rig, D11).

  bun run cutparts <species>                 # = .venv/bin/python tools/cut_parts.py <species>
  bun run cutparts <species> --dry-run       # print the table, write nothing
  bun run cutparts <species> --config F.toml # use another cut config (e.g. a scratch copy)
  bun run cutparts <species> --register kick1 kick2   # only print the alignment of these poses
  bun run cutparts all [--dry-run]           # every tools/parts/*.toml + the grand total vs the app budget

Reads  img/<species>/*.png (transparent source poses) and tools/parts/<species>.toml.
Writes src/art/<species>_parts.{c,h}   const LVGL RGB565A8 descriptors + the PartSet table
       src/art/<species>_props.{c,h}   const props (food, snack, ball, dreamN) when the config has [[prop]]
       img/<species>/.parts/*.png      previews + _recomposite.png / _reference.png (gitignored)

Nothing is written when a base role is missing, a selector finds nothing, or the
RAM-tier parts exceed the arena (`arena_bytes`). Output is deterministic: a
re-run on unchanged inputs leaves the generated files byte-identical.

How it cuts (ported from the parts spike):
- Registration: every source pose is aligned to the reference pose before
  cutting, so one set of boxes works for all poses. Same canvas: the integer
  translation that best matches the reference head window (silhouette + dark
  features, FFT cross-correlation). Another canvas (the 1254x1254 kick poses):
  a scale search first, then the translation. Each pose prints its score.
- Downscale = per-output-pixel MAJORITY VOTE over palette labels (not LANCZOS):
  the art is flat pixel art, so voting keeps every colour exact (no blur, no
  halo) and keeps 1-art-pixel outlines intact.
- One ownership map decides head vs body per output pixel, so the seam never
  leaves a hole or a double-drawn pixel. The body continues up under the chin
  (neck fill) so a head bob or a big baby head never shows a gap.

Methods (per [[part]]):
  base          body / head from the reference pose ([base] in the config)
  feature       one connected feature: box ∩ within ∩ select, flooded from a seed
  variant_body  the body of another pose (opaque minus the reference head, plus
                the base split's neck fill + shoulder outline)
  region        a drawn-in eye set: the source inside the dilated base mask (∩ box),
                plus what differs from the reference in `extra` boxes; covers the
                base patch
  overlay       what a pose adds over the reference: differing pixels in a box
                (minus exclude boxes, small blobs dropped) + `solid` boxes
  appendage     an ear / crest / tail: the silhouette inside a box. Cut from the
                reference it is drawn at rest and is taken out of its parent,
                which keeps a `join_px` band of it so a moved appendage never
                shows a hole; cut from another pose it is what that pose adds
                (shown only by its tic). `tic_source` measures the tic offset.

Head / body split ([base] split, openspec parts-all-animals D2):
  outline   (default) the filled face + an outline ring (panda, cheetah)
  line      a polyline in source px: head above, body below (one-blob animals)
  neck      head = above the narrowest silhouette row inside `neck_box`
  line / neck: the body continues `overlap_px` up behind the head (each body
  column's top pixel repeated upward), so a head bob never shows a gap.

Props ([[prop]]): an objects/*.png fitted into a size x size box, majority-vote
downscaled with its own palette, written uncropped into <species>_props.{c,h}.
"""
import argparse
import re
import sys
import tomllib
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
PART_ROLE_H = ROOT / "src" / "rig" / "part_role.h"
TRANSPARENT = 255                         # label for "no pixel"
ALIGN = 4                                 # = PART_ARENA_ALIGN in part_set.h
BASE_ROLES = ["body", "head", "pupil_l", "pupil_r", "closed_l", "closed_r",
              "mouth_smile", "mouth_open"]
PREVIEW_BG = (120, 190, 230, 255)
REG_DARK_L = 60                           # "dark feature" threshold for registration
REG_WINDOW_PAD = 20                       # source px around the reference head
REG_MAX_SHIFT = 80                        # same-canvas translation search radius
TIC_MAX_SHIFT = 10                        # device px searched for an appendage's tic offset
TIC_MIN_IOU = 0.3                         # below this overlap the tic offset stays (0, 0)
SPLITS = ("outline", "line", "neck")
SICK_MODES = ("overlay", "recolor")
PROP_ROLES = re.compile(r"^(food|snack|ball|dream[1-9])$")
PARTS_DIR = ROOT / "tools" / "parts"
ART_DIR = ROOT / "src" / "art"
FIRMWARE_BIN = ROOT / ".pio" / "build" / "esp32dev" / "firmware.bin"
BUDGET_WARN = 0.85                        # warn when the art passes this share of APP_BUDGET
# App partition size of the stock Arduino-ESP32 tables this project uses.
APP_PARTITION = {"no_ota.csv": 0x200000, "huge_app.csv": 0x300000,
                 "max_app_4MB.csv": 0x3E0000, "default.csv": 0x140000,
                 "min_spiffs.csv": 0x1E0000}


class CutError(Exception):
    pass


def padded(n):
    return (n + ALIGN - 1) // ALIGN * ALIGN


def roles_from_header():
    """Role names in enum order, parsed from src/rig/part_role.h (one source of truth)."""
    text = PART_ROLE_H.read_text()
    body = re.search(r"typedef enum PartRole\s*\{(.*?)\}\s*PartRole;", text, re.S).group(1)
    body = re.sub(r"//[^\n]*", "", body)
    names = re.findall(r"\bR_([A-Z0-9_]+)\b", body)
    return [n.lower() for n in names if n != "COUNT"]


# --------------------------------------------------------------------------
# mask helpers (no scipy in the venv)
# --------------------------------------------------------------------------
def flood(mask, seed):
    """Connected component of `mask` containing seed (x, y)."""
    img = Image.fromarray((mask * 255).astype(np.uint8)).copy()
    ImageDraw.floodfill(img, seed, 128)
    return np.array(img) == 128


def fill_holes(mask):
    pad = np.pad(mask, 1)
    outside = flood(~pad, (0, 0))
    return ~outside[1:-1, 1:-1]


def dilate(mask, r):
    out = mask.copy()
    for _ in range(r):
        m = out.copy()
        m[1:] |= out[:-1]; m[:-1] |= out[1:]
        m[:, 1:] |= out[:, :-1]; m[:, :-1] |= out[:, 1:]
        out = m
    return out


def box_mask(shape, box):
    x0, y0, x1, y1 = box
    m = np.zeros(shape, bool)
    m[y0:y1, x0:x1] = True
    return m


def median_seed(mask):
    """A pixel of `mask` (the middle one in row-major order) to flood from."""
    ys, xs = np.nonzero(mask)
    i = len(xs) // 2
    return int(xs[i]), int(ys[i])


def keep_largest(rgba):
    """Drop isolated specks (AI-art fringe): keep the largest opaque blob."""
    a = rgba[..., 3] > 0
    best, left = None, a.copy()
    while left.any():
        comp = flood(left, median_seed(left))
        if best is None or comp.sum() > best.sum():
            best = comp
        left &= ~comp
    out = rgba.copy()
    out[~best] = 0
    return out


def largest_blob(mask):
    """The largest connected component of a bool mask (empty stays empty)."""
    best, left = np.zeros_like(mask), mask.copy()
    while left.any():
        comp = flood(left, median_seed(left))
        if comp.sum() > best.sum():
            best = comp
        left &= ~comp
    return best


def polyline_rows(line, w):
    """Per-column y of a polyline [[x, y], ...] (source px), held flat past its ends."""
    pts = sorted((float(x), float(y)) for x, y in line)
    xs, ys = [p[0] for p in pts], [p[1] for p in pts]
    return np.interp(np.arange(w), xs, ys)


def crop(rgba):
    ys, xs = np.nonzero(rgba[..., 3])
    if len(xs) == 0:
        return None
    x0, y0, x1, y1 = xs.min(), ys.min(), xs.max() + 1, ys.max() + 1
    return rgba[y0:y1, x0:x1], int(x0), int(y0)


def place(src, shape, dx, dy):
    """`src` pasted onto an empty canvas of `shape` with its origin at (dx, dy)."""
    out = np.zeros(shape[:2] + src.shape[2:], src.dtype)
    h, w = shape[:2]
    sh, sw = src.shape[:2]
    x0, y0 = max(dx, 0), max(dy, 0)
    x1, y1 = min(dx + sw, w), min(dy + sh, h)
    if x1 > x0 and y1 > y0:
        out[y0:y1, x0:x1] = src[y0 - dy:y1 - dy, x0 - dx:x1 - dx]
    return out


def channels(rgba):
    a = rgba[..., 3] > 128
    return a, a & (rgba[..., :3].mean(-1) < REG_DARK_L)


def resize_mask(m, s):
    h, w = m.shape
    im = Image.fromarray((m * 255).astype(np.uint8))
    im = im.resize((max(1, round(w * s)), max(1, round(h * s))), Image.BILINEAR)
    return np.array(im) >= 128


def best_shift(templates, sources, limit=None, centre=(0, 0)):
    """Integer (dx, dy) moving the source onto the reference that maximises
    sum T(p) * S(p - d) over all channels (FFT cross-correlation, no wrap).
    templates: reference-sized float arrays (+1/-1 inside the window, 0 out).
    sources:   bool arrays (any size). Returns (dx, dy, corr)."""
    hr, wr = templates[0].shape
    hs, ws = sources[0].shape
    H, W = hr + hs, wr + ws
    acc = None
    for t, s in zip(templates, sources):
        tp = np.zeros((H, W)); tp[:hr, :wr] = t
        sp = np.full((H, W), -1.0); sp[:hs, :ws] = np.where(s, 1.0, -1.0)
        c = np.fft.irfft2(np.fft.rfft2(tp) * np.conj(np.fft.rfft2(sp)), s=(H, W))
        acc = c if acc is None else acc + c
    dys = np.arange(H); dys = np.where(dys < hr, dys, dys - H)
    dxs = np.arange(W); dxs = np.where(dxs < wr, dxs, dxs - W)
    if limit is not None:
        ok_y = np.abs(dys - centre[1]) <= limit
        ok_x = np.abs(dxs - centre[0]) <= limit
        acc = np.where(ok_y[:, None] & ok_x[None, :], acc, -np.inf)
    iy, ix = np.unravel_index(int(np.argmax(acc)), acc.shape)
    return int(dxs[ix]), int(dys[iy]), float(acc[iy, ix])


def rgb565a8(rgba):
    """LVGL RGB565A8: RGB565 plane (little-endian) then the A8 plane."""
    r = rgba[..., 0].astype(np.uint16)
    g = rgba[..., 1].astype(np.uint16)
    b = rgba[..., 2].astype(np.uint16)
    c565 = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)
    return c565.astype("<u2").tobytes() + rgba[..., 3].tobytes()


def select(expr, im):
    env = {"R": im[..., 0], "G": im[..., 1], "B": im[..., 2], "A": im[..., 3],
           "L": im[..., :3].mean(-1), "np": np}
    try:
        return np.asarray(eval(expr, {"__builtins__": {}}, env), bool)  # trusted repo config
    except Exception as e:
        raise CutError(f"bad selector {expr!r}: {e}")


# --------------------------------------------------------------------------
class Cutter:
    def __init__(self, species, cfg):
        self.sp = species
        self.cfg = cfg
        self.src_dir = ROOT / "img" / species
        # Pose names the config uses -> the file stem in img/<species>/
        # (e.g. closed = "blink2" for the giraffe's 3-frame blink).
        self.aliases = dict(cfg.get("sources", {}))
        self.split = cfg.get("base", {}).get("split", "outline")
        if self.split not in SPLITS:
            raise CutError(f"[base] split {self.split!r}: use one of {', '.join(SPLITS)}")
        self.ref_name = cfg.get("reference", "happy")
        self.ref = self._load(self.ref_name)
        self.shape = self.ref.shape[:2]
        ys = np.nonzero((self.ref[..., 3] > 128).any(1))[0]
        src_h = cfg.get("source_h", int(ys.max() + 1 - ys.min()))   # reference's opaque rows
        self.S = cfg["target_h"] / src_h                           # source -> device scale
        self.parts_cfg = {p["role"]: p for p in cfg["part"]}
        self._raw, self._reg, self._masks, self._votes, self._labels = {}, {}, {}, {}, {}
        self._app_masks = {}
        self.reg_info = {}
        self._base = None
        pal_src = cfg.get("palette_sources") or sorted(self._sources_used())
        self.pal = self._palette([self._raw_img(n) for n in pal_src])
        # Extra poses add only the colours they bring (each judged on its own
        # pixel count, so a small sweat drop or book isn't drowned out); the
        # base palette's order and colours stay as they were.
        for n in cfg.get("palette_extra", []):
            self.pal = self._extend_palette(self.pal, self._raw_img(n))

    # ---- sources -------------------------------------------------------------
    def _load(self, name):
        path = self.src_dir / f"{self.aliases.get(name, name)}.png"
        if not path.exists():
            raise CutError(f"missing source pose {path.relative_to(ROOT)}")
        im = np.array(Image.open(path).convert("RGBA")).astype(np.int32)
        # canvas_pad = [right, bottom]: transparent px added to every pose, so
        # a registered kick body that reaches past the reference canvas isn't
        # clipped. Right/bottom only: every config coordinate stays valid.
        pr, pb = self.cfg.get("canvas_pad", [0, 0])
        if pr or pb:
            im = np.pad(im, ((0, int(pb)), (0, int(pr)), (0, 0)))
        return im

    def _raw_img(self, name):
        if name not in self._raw:
            self._raw[name] = self.ref if name == self.ref_name else self._load(name)
        return self._raw[name]

    def _sources_used(self):
        names = {self.ref_name}
        for p in self.cfg["part"]:
            if "source" in p:
                names.add(p["source"])
            if "tic_source" in p:
                names.add(p["tic_source"])
        for m in self.cfg.get("masks", {}).values():
            names.add(m["source"])
        return names

    def src(self, name):
        """The pose, registered onto the reference canvas."""
        if name not in self._reg:
            self._reg[name] = self._register(name)
        return self._reg[name]

    # ---- registration ----------------------------------------------------------
    def _templates(self, scale=1.0):
        win = self._reg_window()
        a, d = channels(self.ref)
        if scale != 1.0:
            win, a, d = resize_mask(win, scale), resize_mask(a, scale), resize_mask(d, scale)
        return [np.where(win, np.where(m, 1.0, -1.0), 0.0) for m in (a, d)], int(win.sum())

    def _reg_window(self):
        head = self.base()["head"]
        ys, xs = np.nonzero(head)
        h, w = self.shape
        p = REG_WINDOW_PAD
        return box_mask(self.shape, (max(xs.min() - p, 0), max(ys.min() - p, 0),
                                     min(xs.max() + 1 + p, w), min(ys.max() + 1 + p, h)))

    def _register(self, name):
        raw = self._raw_img(name)
        if name == self.ref_name:
            self.reg_info[name] = (1.0, 0, 0, 1.0)
            return raw
        fixed = self.cfg.get("register", {}).get(name)
        if fixed is not None:
            # [register] pose = [dx, dy] or [scale, dx, dy]: a pose whose head
            # is DRAWN elsewhere (a slumped sleepy head under a cap) aligns on
            # what the config says instead of the head-window search.
            scale, dx, dy = (1.0, *fixed) if len(fixed) == 2 else fixed
            scale, dx, dy = float(scale), int(dx), int(dy)
            if scale != 1.0:
                h, w = raw.shape[:2]
                raw = np.array(Image.fromarray(raw.astype(np.uint8)).resize(
                    (round(w * scale), round(h * scale)), Image.NEAREST)).astype(np.int32)
            self.reg_info[name] = (scale, dx, dy, None)
            return place(raw, self.shape, dx, dy)
        if raw.shape == self.ref.shape:
            tpl, n = self._templates()
            dx, dy, c = best_shift(tpl, channels(raw), limit=REG_MAX_SHIFT)
            scale = 1.0
            out = place(raw, self.shape, dx, dy)
        else:
            scale, dx, dy, c, n = self._register_scaled(raw)
            h, w = raw.shape[:2]
            im = Image.fromarray(raw.astype(np.uint8)).resize(
                (round(w * scale), round(h * scale)), Image.NEAREST)
            out = place(np.array(im).astype(np.int32), self.shape, dx, dy)
        score = (c / (2 * n) + 1) / 2          # fraction of window px that agree (2 channels)
        self.reg_info[name] = (scale, dx, dy, score)
        return out

    def _register_scaled(self, raw):
        """Other canvas: scale search on the head window, then the translation."""
        a, d = channels(raw)

        def search(res, scales, limit=None, centre=(0, 0)):
            tpl, n = self._templates(res)
            best = None
            for s in scales:
                s = round(float(s), 4)
                srcs = [resize_mask(a, s * res), resize_mask(d, s * res)]
                dx, dy, c = best_shift(tpl, srcs, limit, centre)
                if best is None or c / n > best[3] / best[4]:
                    best = (s, dx, dy, c, n)
            return best

        s, dx, dy, _, _ = search(0.25, np.arange(0.60, 1.401, 0.01))          # coarse
        s, dx, dy, _, _ = search(0.5, s + np.arange(-0.012, 0.0121, 0.003),   # fine scale
                                 limit=8, centre=(dx * 2, dy * 2))
        return search(1.0, [s], limit=6, centre=(dx * 2, dy * 2))             # full-res shift

    # ---- palette + labels ------------------------------------------------------
    @staticmethod
    def _palette(imgs):
        cols = np.concatenate([im[im[..., 3] > 128][:, :3] for im in imgs])
        q = (cols // 6) * 6 + 3
        uniq, counts = np.unique(q, axis=0, return_counts=True)
        order = np.argsort(-counts, kind="stable")
        pal = []
        for i in order:
            if counts[i] < 0.0004 * len(q):
                break
            c = uniq[i]
            if all(np.abs(c - p).sum() > 30 for p in pal):
                pal.append(c)
        return np.array(pal, dtype=np.int32)

    @staticmethod
    def _extend_palette(pal, im, frac=0.0005):
        cols = im[im[..., 3] > 128][:, :3]
        q = (cols // 6) * 6 + 3
        uniq, counts = np.unique(q, axis=0, return_counts=True)
        out = [p for p in pal]
        for i in np.argsort(-counts, kind="stable"):
            if counts[i] < frac * len(q):
                break
            if all(np.abs(uniq[i] - p).sum() > 30 for p in out):
                out.append(uniq[i])
        return np.array(out, dtype=np.int32)

    def labels(self, name):
        if name not in self._labels:
            im = self.src(name)
            rgb = im[..., :3].reshape(-1, 1, 3)
            d = ((rgb - self.pal[None]) ** 2).sum(-1)
            lab = d.argmin(1).astype(np.uint8).reshape(im.shape[:2])
            lab[im[..., 3] <= 128] = TRANSPARENT
            self._labels[name] = lab
        return self._labels[name]

    def nearest(self, rgb):
        return int(((self.pal - np.array(rgb)) ** 2).sum(-1).argmin())

    # ---- majority-vote downscale ------------------------------------------------
    def grid(self):
        h, w = self.shape
        ow, oh = int(round(w * self.S)), int(round(h * self.S))
        xb = np.floor(np.arange(ow + 1) / self.S).astype(int).clip(0, w)
        yb = np.floor(np.arange(oh + 1) / self.S).astype(int).clip(0, h)
        return ow, oh, xb, yb

    def vote(self, lab):
        """Mode of uint8 labels over each output pixel's source footprint
        (ties -> the smaller label, like np.bincount(...).argmax())."""
        ow, oh, xb, yb = self.grid()
        lab = lab[:yb[-1], :xb[-1]]
        out = np.zeros((oh, ow), np.uint8)
        best = np.full((oh, ow), -1, np.int64)
        for v in np.unique(lab):
            m = (lab == v).astype(np.int32)
            c = np.add.reduceat(np.add.reduceat(m, yb[:-1], axis=0), xb[:-1], axis=1)
            upd = c > best
            out[upd] = v
            best[upd] = c[upd]
        return out

    def voted_labels(self, name):
        if name not in self._votes:
            self._votes[name] = self.vote(self.labels(name))
        return self._votes[name]

    def vmask(self, mask):
        return self.vote(mask.astype(np.uint8)) == 1

    def vbox(self, box):
        """Output-pixel mask of a source-px box [x0, y0, x1, y1]."""
        return self.vmask(box_mask(self.shape, box))

    def diff(self, name, tol=None):
        """Output pixels where the (registered, voted) pose differs from the
        reference: opaque vs transparent, or palette colours more than `tol`
        apart (sum of |dR|+|dG|+|dB|), so near-twin palette entries don't count."""
        tol = self.cfg.get("diff_tol", 48) if tol is None else tol
        a, b = self.voted_labels(name), self.voted_labels(self.ref_name)
        ta, tb = a == TRANSPARENT, b == TRANSPARENT
        pa = self.pal[np.where(ta, 0, a)]
        pb = self.pal[np.where(tb, 0, b)]
        far = np.abs(pa - pb).sum(-1) > tol
        return (ta != tb) | (~ta & ~tb & far)

    @staticmethod
    def drop_thin(mask, thick):
        """Keep only the blobs that contain a thick x thick square somewhere:
        drops the 1-px outline slivers where two poses' silhouettes differ by a
        pixel, but keeps a real feature whole (thin bits attached included)."""
        if thick <= 1:
            return mask
        core = mask.copy()
        h, w = mask.shape
        for dy in range(thick):
            for dx in range(thick):
                sh = np.zeros_like(mask)
                sh[:h - dy, :w - dx] = mask[dy:, dx:]
                core &= sh
        out, left = np.zeros_like(mask), mask.copy()
        while left.any():
            comp = flood(left, median_seed(left))
            if (comp & core).any():
                out |= comp
            left &= ~comp
        return out

    @staticmethod
    def drop_small(mask, min_px):
        """Remove connected blobs smaller than min_px (fringe / registration noise)."""
        if min_px <= 1:
            return mask
        out, left = mask.copy(), mask.copy()
        while left.any():
            comp = flood(left, median_seed(left))
            if comp.sum() < min_px:
                out &= ~comp
            left &= ~comp
        return out

    def to_rgba(self, lab_small, keep):
        h, w = lab_small.shape
        rgba = np.zeros((h, w, 4), np.uint8)
        ok = keep & (lab_small != TRANSPARENT)
        rgba[ok, :3] = self.pal[lab_small[ok]]
        rgba[ok, 3] = 255
        return rgba

    # ---- masks -----------------------------------------------------------------
    def mask(self, name):
        """A source-res mask by name: `face`, a [masks.*] entry, or a feature part."""
        if name in self._masks:
            return self._masks[name]
        if name == "face":
            m = self.base()["face"]
        elif name in self.cfg.get("masks", {}):
            m = self._feature_mask(self.cfg["masks"][name], name)
        elif name in self.parts_cfg and self.parts_cfg[name]["method"] == "feature":
            m = self._feature_mask(self.parts_cfg[name], name)
        else:
            raise CutError(f"unknown mask {name!r}")
        self._masks[name] = m
        return m

    def _feature_mask(self, spec, name):
        im = self.src(spec["source"])
        m = im[..., 3] > 128
        if "box" in spec:
            m &= box_mask(self.shape, spec["box"])
        if "within" in spec:
            m &= dilate(self.mask(spec["within"]), spec.get("within_dilate", 0))
        m &= select(spec["select"], im)
        seed = m & select(spec["seed"], im) if "seed" in spec else m
        if not seed.any():
            raise CutError(f"{name}: selector/seed found no pixels in {spec['source']}")
        comp = flood(m, median_seed(seed))
        if spec.get("fill_holes"):
            comp = fill_holes(comp)
        return comp

    # ---- base: head / body ownership on the reference -----------------------------
    def base(self):
        if self._base is not None:
            return self._base
        b = self.cfg["base"]
        im = self.ref
        A = im[..., 3] > 128
        rows = np.arange(self.shape[0])[:, None]
        if self.split != "outline":
            self._base = self._base_cut(b, im, A, rows)
            return self._base
        face = flood(A & select(b["face_select"], im), tuple(b["face_seed"]))
        face_f = fill_holes(face)
        ring = (dilate(face_f, b["ring_px"]) & ~face_f & A
                & ((rows < b["shoulder_y"]) | select(b["outline_select"], im)))
        ears = A & (rows < b["ears_max_y"]) & ~face_f
        head = face_f | ring | ears
        head |= A & (rows < b["body_top_y"])       # stray outline px above the shoulders
        self._base = {"face": face_f, "head": head, "body": A & ~head}
        return self._base

    def _base_cut(self, b, im, A, rows):
        """`line` / `neck` split: head = the opaque pixels above a cut line."""
        h, w = self.shape
        if self.split == "line":
            if "line" not in b:
                raise CutError("[base] split = \"line\" needs line = [[x, y], ...] (source px)")
            cut_y = polyline_rows(b["line"], w)[None, :]
        else:
            if "neck_y" in b:                    # explicit cut row wins
                y_cut = int(b["neck_y"])
            elif "neck_box" in b:
                x0, y0, x1, y1 = b["neck_box"]
                width = A[y0:y1, x0:x1].sum(1)
                width = np.where(width > 0, width, width.max() + 1)   # rows that miss the neck
                y_cut = y0 + int(np.argmin(width))   # the narrowest row (the topmost on a tie)
            else:
                raise CutError("[base] split = \"neck\" needs neck_box = [x0, y0, x1, y1] (or neck_y)")
            self.neck_cut_y = y_cut
            cut_y = np.full((1, w), float(y_cut))
        head = A & (rows < cut_y)
        for bx in b.get("body_boxes", []):      # forced to the body (e.g. a raised tail)
            head &= ~box_mask(self.shape, bx)
        if "face_select" in b:                   # an optional face mask (for paint clips)
            face = fill_holes(flood(A & select(b["face_select"], im), tuple(b["face_seed"])))
        else:
            face = fill_holes(head) & A
        return {"face": face, "head": head, "body": A & ~head}

    def _patch_label(self):
        pc = self.cfg["patch_colour"]
        excl = np.zeros(self.shape, bool)
        for n in pc.get("exclude", []):
            excl |= self.mask(n)
        excl = dilate(excl, pc.get("exclude_dilate", 0))
        meds = [np.median(self.ref[self.mask(n) & ~excl][:, :3], axis=0) for n in pc["masks"]]
        return self.nearest(np.mean(meds, axis=0))

    def cut_base(self):
        """body + head RGBA (output px) and the first body-only output row."""
        b = self.cfg["base"]
        bm = self.base()
        lab_flat = self.labels(self.ref_name).copy()
        for p in b.get("paint", []):
            m = dilate(self.mask(p["mask"]), p.get("dilate", 0)) & self.mask(p["clip"])
            lab_flat[m] = self._patch_label() if p["colour"] == "patch" else self.nearest(p["colour"])

        own = np.zeros(self.shape, np.uint8)
        own[bm["body"]] = 1
        own[bm["head"]] = 2
        own_s = self.vote(own)
        flat_s = self.vote(lab_flat)
        # Appendages cut from the reference (ears, a tail) leave their parent:
        # they draw from their own slot, so they can move.
        joins = []
        for role, spec in self.rest_appendages():
            m = self.appendage_mask(role, spec)
            own_s[m] = 0
            joins.append((m, 2 if spec.get("attach", "head") == "head" else 1, spec))
        head_rgba = self.to_rgba(flat_s, own_s == 2)
        body_rgba = self.to_rgba(flat_s, own_s == 1)

        hs, bs = own_s == 2, own_s == 1
        self._head_s = hs
        self._own_s = own_s
        first_body_row = next(y for y in range(hs.shape[0]) if bs[y].any() and not hs[y].any())
        self.fill_under_head(body_rgba, first_body_row, bs[first_body_row])
        for m, parent, spec in joins:
            self.join_fill(head_rgba if parent == 2 else body_rgba, own_s == parent, m, spec, flat_s)
        return body_rgba, head_rgba, first_body_row

    def fill_under_head(self, body_rgba, first_body_row, row=None, variant=False):
        """The body continues up behind the head so a bob never shows a gap."""
        if self.split == "outline":
            self.neck_fill(body_rgba, first_body_row, row)
        else:
            self.overlap_fill(body_rgba, bridge=variant)

    def overlap_fill(self, body_rgba, bridge=False):
        """`line` / `neck` split: each body column's top pixel repeats up to
        `overlap_px` rows behind the head (head-owned pixels only, so the rest
        pose is unchanged). bridge (variant bodies): also fill an empty gap
        between the body and a head pixel within reach (another pose's body
        may stop short of the reference head). `overlap_colour` recolours the
        band's inside (its left/right edge pixels keep the repeated outline).
        In place."""
        b = self.cfg["base"]
        n = int(b.get("overlap_px", 3))
        hs = self._head_s
        op = body_rgba[..., 3] > 0
        band = np.zeros_like(op)
        for x in range(op.shape[1]):
            ys = np.nonzero(op[:, x])[0]
            if len(ys) == 0:
                continue
            top = ys[0]
            reach = top                       # bridge: fill up to the first head px within n rows
            if bridge:
                for k in range(1, n + 1):
                    if top - k >= 0 and hs[top - k, x]:
                        reach = top - k
                        break
            for k in range(1, n + 1):
                y = top - k
                if y < 0 or op[y, x] or not (hs[y, x] or y > reach):
                    break
                body_rgba[y, x] = body_rgba[top, x]
                band[y, x] = True
        if "overlap_colour" in b and band.any():
            op = body_rgba[..., 3] > 0
            inner = band.copy()
            inner[:, 1:] &= op[:, :-1]
            inner[:, :-1] &= op[:, 1:]
            inner[:, 0] = inner[:, -1] = False
            body_rgba[inner, :3] = self.pal[self.nearest(b["overlap_colour"])]

    def join_fill(self, rgba, parent, m, spec, flat_s):
        """A rest appendage's parent keeps `join_px` px of the cut, so moving
        the appendage never shows a hole. join_fill = "source" (default) keeps
        the appendage's own pixels there (the rest pose is unchanged);
        "parent" grows the parent's neighbouring colours into it. In place."""
        jp = int(spec.get("join_px", 3))
        J = m & dilate(parent, jp) & ~parent
        if not J.any():
            return
        mode = spec.get("join_fill", "source")
        if mode == "source":
            add = self.to_rgba(flat_s, J)
            rgba[J] = add[J]
            return
        if mode != "parent":
            raise CutError(f"{spec['role']}: join_fill {mode!r}: use \"source\" or \"parent\"")
        cur = rgba[..., 3] > 0
        h, w = cur.shape
        for _ in range(jp):
            ring = dilate(cur, 1) & J & ~cur
            if not ring.any():
                break
            for y, x in zip(*np.nonzero(ring)):
                for dy, dx in ((-1, 0), (1, 0), (0, -1), (0, 1)):
                    yy, xx = y + dy, x + dx
                    if 0 <= yy < h and 0 <= xx < w and cur[yy, xx]:
                        rgba[y, x] = rgba[yy, xx]
                        break
            cur |= ring

    # ---- appendages (ears, crest, tail) ----------------------------------------------
    def rest_appendages(self):
        """Appendage parts cut from the reference: drawn at rest, out of their parent."""
        return [(r, s) for r, s in self.parts_cfg.items()
                if s["method"] == "appendage" and s.get("source", self.ref_name) == self.ref_name]

    def appendage_mask(self, role, spec):
        """Output-px mask of an appendage: the source's opaque pixels inside
        `box` (minus `exclude` boxes, ∩ `select`, flooded from `seed`). From
        another pose: only what it adds over the reference. One blob unless
        keep_largest = false."""
        if role in self._app_masks:
            return self._app_masks[role]
        if "box" not in spec:
            raise CutError(f"{role}: appendage needs a box")
        src = spec.get("source", self.ref_name)
        im = self.src(src)
        m = (im[..., 3] > 128) & box_mask(self.shape, spec["box"])
        for ex in spec.get("exclude", []):
            m &= ~box_mask(self.shape, ex)
        if "select" in spec:
            m &= select(spec["select"], im)
        if "seed" in spec:
            seed = m & select(spec["seed"], im)
            if not seed.any():
                raise CutError(f"{role}: seed found no pixels in {src}")
            m = flood(m, median_seed(seed))
        ms = self.vmask(m) & (self.voted_labels(src) != TRANSPARENT)
        if src != self.ref_name and spec.get("diff", True):
            ms &= self.diff(src)
            ms = self.drop_small(self.drop_thin(ms, spec.get("min_thick", 2)), spec.get("min_blob", 3))
        if spec.get("keep_largest", True):
            ms = largest_blob(ms)
        if not ms.any():
            raise CutError(f"{role}: the appendage box found nothing in {src}")
        self._app_masks[role] = ms
        return ms

    def tic_offset(self, role, spec, part):
        """Where the appendage sits in `tic_source`, device px: the shift with
        the best overlap (IoU) between it and what the tic pose has near its
        box outside the resting head / body. `tic = [dx, dy]` overrides.
        Returns ((dx, dy), IoU or None)."""
        if "tic" in spec:
            return tuple(int(v) for v in spec["tic"]), None
        if "tic_source" not in spec:
            return (0, 0), None
        R = TIC_MAX_SHIFT
        A = part["mask"]
        T = self.voted_labels(spec["tic_source"])
        B = (T != TRANSPARENT) & dilate(self.vbox(spec["box"]), R) & (self._own_s == 0)
        ys, xs = np.nonzero(A)
        h, w = T.shape
        nA, nB = len(ys), int(B.sum())
        best = ((-1.0, 0), (0, 0))
        for dy in range(-R, R + 1):
            for dx in range(-R, R + 1):
                yy, xx = ys + dy, xs + dx
                ok = (yy >= 0) & (yy < h) & (xx >= 0) & (xx < w)
                inter = int(B[yy[ok], xx[ok]].sum())
                iou = inter / max(1, nA + nB - inter)
                key = (round(iou, 6), -(dx * dx + dy * dy))
                if key > best[0]:
                    best = (key, (dx, dy))
        if best[0][0] < TIC_MIN_IOU:      # the tic pose has no such shape near (e.g. the tail moved sides)
            return (0, 0), best[0][0]
        return best[1], best[0][0]

    def neck_fill(self, body_rgba, first_body_row, row=None):
        """The body continues up under the chin in body colour (so a head bob or
        a big baby head never shows a gap), and the shoulder tops beside the
        chin get an outline. In place, on an output-px body."""
        b = self.cfg["base"]
        hs = self._head_s
        if row is not None:       # the base body: measure the neck span once
            xs = np.nonzero(row)[0]
            self._neck_x = (xs.min() + b["neck_inset"], xs.max() - b["neck_inset"])
        x0, x1 = self._neck_x     # variant bodies reuse the base's neck span
        body_col = self.pal[self.nearest(b["neck_colour"])]
        for y in range(int(b["neck_top_y"] * self.S), first_body_row):
            for x in range(x0, x1 + 1):
                if body_rgba[y, x, 3] == 0 and hs[y, x]:
                    body_rgba[y, x, :3] = body_col
                    body_rgba[y, x, 3] = 255
        black = self.pal[self.nearest(b["outline_colour"])]
        op = body_rgba[..., 3] > 0
        edge = np.zeros_like(op)
        edge[1:] |= ~op[:-1]; edge[:-1] |= ~op[1:]
        edge[:, 1:] |= ~op[:, :-1]; edge[:, :-1] |= ~op[:, 1:]
        edge &= op
        edge[first_body_row + 3:] = False
        body_rgba[edge, :3] = black

    # ---- parts -------------------------------------------------------------------
    def cut(self):
        parts = {}
        body_rgba, head_rgba, first_body_row = self.cut_base()
        for role, spec in self.parts_cfg.items():
            method = spec["method"]
            if method == "base":
                if role not in ("body", "head"):
                    raise CutError(f"{role}: method 'base' only makes body and head")
                res = crop(keep_largest(body_rgba if role == "body" else head_rgba))
                attach = role
            elif method == "feature":
                m = self.mask(role)
                res = crop(self.to_rgba(self.voted_labels(spec["source"]), self.vmask(m)))
                attach = "head"
            elif method == "variant_body":
                # The base split run on another pose: everything that isn't the
                # reference head, plus the base's neck fill + shoulder outline.
                im = self.src(spec["source"])
                body = (im[..., 3] > 128) & ~self.base()["head"]
                rgba = keep_largest(self.to_rgba(self.voted_labels(spec["source"]),
                                                 self.vmask(body) & ~self._head_s))
                bs = rgba[..., 3] > 0
                fbr = next(y for y in range(bs.shape[0]) if bs[y].any() and not self._head_s[y].any())
                self.fill_under_head(rgba, fbr, variant=True)
                res = crop(keep_largest(rgba))
                attach = "body"
            elif method == "region":
                # A drawn-in eye set: the source inside the dilated base mask
                # (∩ box), plus what differs from the reference inside the
                # `extra` boxes. Covers the base patch fully, so the painted-out
                # head never shows through.
                src = spec["source"]
                vl = self.voted_labels(src)
                vb = self.vbox(spec["box"])
                m = self.vmask(dilate(self.mask(spec["within"]), spec.get("within_dilate", 0))) & vb
                d = np.zeros_like(m)
                for ex in spec.get("extra", []):      # e.g. a worried brow above the patch
                    d |= self.diff(src) & self.vbox(ex)
                m |= self.drop_small(self.drop_thin(d, spec.get("min_thick", 2)), spec.get("min_blob", 3))
                for ex in spec.get("exclude", []):    # e.g. a sweat drop that is its own part
                    m &= ~self.vbox(ex)
                m &= vl != TRANSPARENT
                if spec.get("fill_holes"):
                    m = fill_holes(m) & (vl != TRANSPARENT)
                res = crop(self.to_rgba(vl, m))
                attach = "head"
            elif method == "overlay":
                # What the source adds over the reference: the pixels that
                # differ inside `box` (minus `exclude` boxes), plus everything
                # opaque inside `solid` boxes.
                src = spec["source"]
                vl = self.voted_labels(src)
                m = self.diff(src)
                if "box" in spec:
                    m &= self.vbox(spec["box"])
                if "within" in spec:
                    m &= self.vmask(dilate(self.mask(spec["within"]), spec.get("within_dilate", 0)))
                for ex in spec.get("exclude", []):
                    m &= ~self.vbox(ex)
                m = self.drop_small(self.drop_thin(m, spec.get("min_thick", 2)), spec.get("min_blob", 3))
                for sb in spec.get("solid", []):
                    m |= self.vbox(sb)
                m &= vl != TRANSPARENT
                rgba = self.to_rgba(vl, m)
                if spec.get("keep_largest"):
                    rgba = keep_largest(rgba)
                res = crop(rgba)
                attach = spec.get("attach", "head")
            elif method == "appendage":
                # An ear / crest / tail. From the reference: drawn at rest (and
                # already taken out of its parent by cut_base). From another
                # pose: what that pose adds, shown only by the tic.
                m = self.appendage_mask(role, spec)
                res = crop(self.to_rgba(self.voted_labels(spec.get("source", self.ref_name)), m))
                attach = spec.get("attach", "head")
            else:
                raise CutError(f"{role}: unknown method {method!r}")
            if res is None:
                raise CutError(f"{role}: nothing left after the downscale")
            rgba, x, y = res
            dx, dy = spec.get("nudge", [0, 0])
            parts[role] = {"rgba": rgba, "x": x + dx, "y": y + dy,
                           "attach": spec.get("attach", attach),
                           "ram": bool(spec.get("ram", False)),
                           "source": spec.get("source", self.ref_name), "method": method,
                           "tic": (0, 0), "rest": False}
            if method == "appendage":
                p = parts[role]
                p["rest"] = spec.get("source", self.ref_name) == self.ref_name
                p["mask"] = self.appendage_mask(role, spec)
                p["tic"], p["tic_match"] = self.tic_offset(role, spec, p)
                del p["mask"]
        missing = [r for r in BASE_ROLES if r not in parts]
        if missing:
            raise CutError(f"missing base role(s): {', '.join(missing)}")
        return parts, first_body_row

    def look_ranges(self, parts):
        """How far each pupil can shift and stay inside its patch: [l, r, u, d] px."""
        look = {}
        for k in ("l", "r"):
            role = f"pupil_{k}"
            within = self.parts_cfg[role].get("within")
            if not within:
                look[k] = [0, 0, 0, 0]
                continue
            P = self.vmask(self.mask(within))
            p = parts[role]
            ys0, xs0 = np.nonzero(p["rgba"][..., 3] > 0)

            def inside(dx, dy):
                ys, xs = ys0 + p["y"] + dy, xs0 + p["x"] + dx
                if ys.min() < 0 or xs.min() < 0 or ys.max() >= P.shape[0] or xs.max() >= P.shape[1]:
                    return False
                return P[ys, xs].mean() > 0.97
            rng = []
            for d, axis in ((-1, 0), (1, 0), (-1, 1), (1, 1)):
                n = 0
                while n < 12 and inside(*((d * (n + 1), 0) if axis == 0 else (0, d * (n + 1)))):
                    n += 1
                rng.append(n)
            look[k] = rng
        return look


# --------------------------------------------------------------------------
# output
# --------------------------------------------------------------------------
def gen_note(species, config_rel):
    return (f"GENERATED by tools/cut_parts.py from img/{species}/*.png + {config_rel} -- do not edit.\n"
            f"   Regenerate: bun run cutparts {species}")


def partset_extras(cfg):
    """(leanPx, (0xRRGGBB, opa)) from the config: the head lean and the Sick
    recolor (opa 0 = no recolor: Sick uses the sick_face overlay)."""
    lean = int(cfg.get("leanPx", 0))
    if not 0 <= lean <= 8:
        raise CutError(f"leanPx {lean}: use 0 (the rig's 2 px) .. 8")
    mode = cfg.get("sick", "overlay")
    if mode not in SICK_MODES:
        raise CutError(f"sick {mode!r}: use one of {', '.join(SICK_MODES)}")
    if mode == "overlay":
        return lean, (0, 0)
    r, g, b = cfg.get("sick_colour", [96, 200, 72])
    opa = int(cfg.get("sick_opa", 90))      # ~35%
    if not 1 <= opa <= 255:
        raise CutError(f"sick_opa {opa}: use 1..255")
    return lean, ((int(r) << 16) | (int(g) << 8) | int(b), opa)


def emit(species, roles, parts, anchors, look, ram_bytes, total_bytes, config_rel,
         lean=0, recolor=(0, 0)):
    sym = species.upper()
    note = gen_note(species, config_rel)
    h = [f"/* {note} */",
         "#pragma once",
         '#include "../rig/part_set.h"',
         "",
         "#ifdef __cplusplus",
         'extern "C" {',
         "#endif",
         "",
         f"#define {sym}_PARTS_RAM_BYTES   {ram_bytes}u   /* everyday tier, padded (arena) */",
         f"#define {sym}_PARTS_TOTAL_BYTES {total_bytes}u   /* every part's pixels (flash) */",
         "",
         f"extern const PartSet {sym}_PARTSET;",
         "",
         "#ifdef __cplusplus",
         "}",
         "#endif",
         ""]
    c = [f"/* {note}",
         "   LVGL RGB565A8: RGB565 plane (LE) then A8 plane, stride = w*2.",
         "   Rectangles are rig space (grown-up device px, origin top-left). */",
         f'#include "{species}_parts.h"',
         ""]
    present = [r for r in roles if r in parts]
    for r in present:
        data = parts[r]["data"]
        c.append(f"static const uint8_t LV_ATTRIBUTE_LARGE_CONST __attribute__((aligned(4))) "
                 f"{species}_{r}_map[{len(data)}] = {{")
        for i in range(0, len(data), 24):
            c.append("  " + ",".join(f"0x{v:02x}" for v in data[i:i + 24]) + ",")
        c.append("};")
        p = parts[r]
        w, hh = p["rgba"].shape[1], p["rgba"].shape[0]
        c.append(f"static const lv_image_dsc_t {species}_{r}_dsc = {{")
        c.append(f"  .header = {{.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_RGB565A8,")
        c.append(f"             .flags = 0, .w = {w}, .h = {hh}, .stride = {w * 2}}},")
        c.append(f"  .data_size = sizeof({species}_{r}_map),")
        c.append(f"  .data = {species}_{r}_map,")
        c.append("};")
        c.append("")
    c.append(f"const PartSet {sym}_PARTSET = {{")
    c.append(f'  .species = "{species}",')
    c.append("  .parts = {")
    for r in present:
        p = parts[r]
        att = "PART_ATTACH_HEAD" if p["attach"] == "head" else "PART_ATTACH_BODY"
        extra = ""                 # appendage fields, only when set (older sets stay as they were)
        tdx, tdy = p.get("tic", (0, 0))
        if tdx or tdy:
            extra += f", .ticDx = {tdx}, .ticDy = {tdy}"
        if p.get("rest"):
            extra += ", .atRest = 1"
        c.append(f"    [R_{r.upper()}] = {{{p['x']}, {p['y']}, {p['rgba'].shape[1]}, {p['rgba'].shape[0]}, "
                 f"{att}, {1 if p['ram'] else 0}, &{species}_{r}_dsc{extra}}},")
    c.append("  },")
    c.append(f"  .feetX = {anchors['feet'][0]}, .feetY = {anchors['feet'][1]},")
    c.append(f"  .neckX = {anchors['neck'][0]}, .neckY = {anchors['neck'][1]},")
    c.append(f"  .boxFeetX = {anchors['box_feet'][0]}, .boxFeetY = {anchors['box_feet'][1]},"
             f"   /* feet inside the sprite box (-1 = bottom-centre) */")
    c.append(f"  .lookL = {{{', '.join(map(str, look['l']))}}},   /* left, right, up, down px */")
    c.append(f"  .lookR = {{{', '.join(map(str, look['r']))}}},")
    c.append(f"  .ramBytes = {ram_bytes}u,")
    c.append(f"  .totalBytes = {total_bytes}u,")
    c.append(f"  .leanPx = {lean},   /* head lean toward the gaze, px (0 = the rig's 2) */")
    c.append(f"  .sickRecolor = {{0x{recolor[0]:06x}u, {recolor[1]}}},   /* Sick tint on the skin (opa 0 = none) */")
    c.append("};")
    c.append("")
    return "\n".join(h), "\n".join(c)


# --------------------------------------------------------------------------
# props ([[prop]]): food, snack, ball, dreamN -> src/art/<species>_props.{c,h}
# --------------------------------------------------------------------------
def cut_prop(species, spec):
    """One prop: the objects/ source fitted into its box (aspect kept, `margin`
    px clear), majority-vote downscaled over its own palette (hard alpha),
    centred on the uncropped box. Returns an RGBA array (h, w, 4)."""
    role = spec.get("role", "")
    if not PROP_ROLES.match(role):
        raise CutError(f"prop role {role!r}: use food, snack, ball or dream1..dream9")
    src = spec.get("source", "beach_ball" if role == "ball" else role)
    path = ROOT / "img" / species / "objects" / f"{src}.png"
    if not path.exists():
        raise CutError(f"prop {role}: missing {path.relative_to(ROOT)}")
    size = spec.get("size")
    if size is None:
        raise CutError(f"prop {role}: needs size (px, or [w, h])")
    W, H = (size, size) if isinstance(size, int) else (int(size[0]), int(size[1]))
    m = int(spec.get("margin", 2))
    im = np.array(Image.open(path).convert("RGBA")).astype(np.int32)
    ys, xs = np.nonzero(im[..., 3] > 128)
    if len(xs) == 0:
        raise CutError(f"prop {role}: {path.name} has no opaque pixels")
    im = im[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
    ch, cw = im.shape[:2]
    s = min((W - 2 * m) / cw, (H - 2 * m) / ch)
    ow, oh = max(1, round(cw * s)), max(1, round(ch * s))
    pal = Cutter._palette([im])
    d = ((im[..., :3].reshape(-1, 1, 3) - pal[None]) ** 2).sum(-1)
    lab = d.argmin(1).astype(np.uint8).reshape(ch, cw)
    lab[im[..., 3] <= 128] = TRANSPARENT
    xb = np.floor(np.arange(ow + 1) * cw / ow).astype(int).clip(0, cw)
    yb = np.floor(np.arange(oh + 1) * ch / oh).astype(int).clip(0, ch)
    out = np.zeros((oh, ow), np.uint8)
    best = np.full((oh, ow), -1, np.int64)
    for v in np.unique(lab):        # mode per output px (ties -> the smaller label)
        cnt = np.add.reduceat(np.add.reduceat((lab == v).astype(np.int32), yb[:-1], axis=0),
                              xb[:-1], axis=1)
        upd = cnt > best
        out[upd] = v
        best[upd] = cnt[upd]
    small = np.zeros((oh, ow, 4), np.uint8)
    ok = out != TRANSPARENT
    small[ok, :3] = pal[out[ok]]
    small[ok, 3] = 255
    if spec.get("keep_largest"):
        small = keep_largest(small)
    rgba = np.zeros((H, W, 4), np.uint8)
    x0, y0 = (W - ow) // 2, (H - oh) // 2
    rgba[y0:y0 + oh, x0:x0 + ow] = small
    return rgba


def emit_props(species, props, config_rel):
    """<species>_props.{h,c}: one const RGB565A8 descriptor per prop, plus the
    daydream list (const void* const[], the type the descriptor field takes)."""
    sym = species.upper()
    note = gen_note(species, config_rel)
    total = sum(len(p["data"]) for p in props)
    dreams = sorted((p for p in props if p["role"].startswith("dream")), key=lambda p: p["role"])
    h = [f"/* {note} */",
         "#pragma once",
         "#include <lvgl.h>",
         "",
         "#ifdef __cplusplus",
         'extern "C" {',
         "#endif",
         "",
         f"#define {sym}_PROPS_BYTES {total}u   /* every prop's pixels (flash) */",
         ""]
    for p in props:
        hh, w = p["rgba"].shape[:2]
        h.append(f"extern const lv_image_dsc_t {sym}_PROP_{p['role'].upper()};   /* {w}x{hh} */")
    if dreams:
        h.append(f"#define {sym}_PROP_DREAM_N {len(dreams)}")
        h.append(f"extern const void* const {sym}_PROP_DREAMS[{sym}_PROP_DREAM_N];")
    h += ["", "#ifdef __cplusplus", "}", "#endif", ""]
    c = [f"/* {note}",
         "   LVGL RGB565A8: RGB565 plane (LE) then A8 plane, stride = w*2. Uncropped (the fit box). */",
         f'#include "{species}_props.h"',
         ""]
    for p in props:
        r, data = p["role"], p["data"]
        hh, w = p["rgba"].shape[:2]
        c.append(f"static const uint8_t LV_ATTRIBUTE_LARGE_CONST __attribute__((aligned(4))) "
                 f"{species}_prop_{r}_map[{len(data)}] = {{")
        for i in range(0, len(data), 24):
            c.append("  " + ",".join(f"0x{v:02x}" for v in data[i:i + 24]) + ",")
        c.append("};")
        c.append(f"const lv_image_dsc_t {sym}_PROP_{r.upper()} = {{")
        c.append(f"  .header = {{.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_RGB565A8,")
        c.append(f"             .flags = 0, .w = {w}, .h = {hh}, .stride = {w * 2}}},")
        c.append(f"  .data_size = sizeof({species}_prop_{r}_map),")
        c.append(f"  .data = {species}_prop_{r}_map,")
        c.append("};")
        c.append("")
    if dreams:
        c.append(f"const void* const {sym}_PROP_DREAMS[{sym}_PROP_DREAM_N] = {{")
        c.append("  " + ", ".join(f"&{sym}_PROP_{p['role'].upper()}" for p in dreams) + ",")
        c.append("};")
        c.append("")
    return "\n".join(h), "\n".join(c), total


# --------------------------------------------------------------------------
# flash budget (bun run cutparts all)
# --------------------------------------------------------------------------
def app_partition():
    """(table name, app bytes) from platformio.ini's board_build.partitions."""
    ini = (ROOT / "platformio.ini").read_text()
    m = re.search(r"^\s*board_build\.partitions\s*=\s*(\S+)", ini, re.M)
    name = m.group(1) if m else "default.csv"
    if name in APP_PARTITION:
        return name, APP_PARTITION[name]
    local = ROOT / name
    if local.exists():                       # a project table: the app/factory row's size
        for row in local.read_text().splitlines():
            f = [x.strip() for x in row.split("#")[0].split(",")]
            if len(f) >= 5 and f[1] == "app":
                return name, int(f[4], 0)
    return name, None


def linked_art_bytes():
    """Art bytes the last firmware build links: part sets and props that a
    species descriptor names (unreferenced generated data is dropped by the
    linker, so it doesn't count yet)."""
    used = "".join(p.read_text() for p in (ROOT / "src" / "species").glob("*.cpp"))
    n = 0
    for hdr in ART_DIR.glob("*_parts.h"):
        m = re.search(r"#define (\w+)_PARTS_TOTAL_BYTES (\d+)u", hdr.read_text())
        if m and f"{m.group(1)}_PARTSET" in used:
            n += int(m.group(2))
    for hdr in ART_DIR.glob("*_props.h"):
        t = hdr.read_text()
        sym = re.search(r"#define (\w+)_PROPS_BYTES", t).group(1)
        for name, w, h in re.findall(r"const lv_image_dsc_t (\w+);\s*/\* (\d+)x(\d+) \*/", t):
            if name in used or (name.startswith(f"{sym}_PROP_DREAM") and f"{sym}_PROP_DREAMS" in used):
                n += int(w) * int(h) * 3
    return n


def report_budget(total):
    name, app = app_partition()
    print(f"\n  art total (parts + props, every config): {total} B = {total / 1024:.1f} KiB")
    if app is None:
        print(f"  (unknown partition table {name}: no budget check)")
        return
    if FIRMWARE_BIN.exists():
        non_art = FIRMWARE_BIN.stat().st_size - linked_art_bytes()
        budget = app - non_art
        print(f"  APP_BUDGET {budget} B = {name} app {app} B - firmware without art ~{non_art} B "
              f"(.pio/build/esp32dev/firmware.bin minus the art it links)")
    else:
        budget = app
        print(f"  APP_BUDGET {budget} B = the whole {name} app partition "
              f"(no .pio/build/esp32dev/firmware.bin: run bun compile for the real number)")
    pct = 100.0 * total / budget if budget > 0 else float("inf")
    print(f"  art uses {pct:.1f}% of APP_BUDGET")
    if total > BUDGET_WARN * budget:
        print(f"  WARNING: art is over {int(BUDGET_WARN * 100)}% of APP_BUDGET "
              f"({total} B > {int(BUDGET_WARN * budget)} B)", file=sys.stderr)


def cut_species(species_arg, cfg_path, dry_run=False, register=None):
    """Cut one species. Returns its byte counts (dict), or an exit code (int)."""
    if not cfg_path.exists():
        print(f"error: no cut config {cfg_path}", file=sys.stderr)
        return 2
    cfg = tomllib.loads(cfg_path.read_text())
    try:
        config_rel = cfg_path.resolve().relative_to(ROOT).as_posix()
    except ValueError:
        config_rel = cfg_path.name
    species = cfg.get("species", species_arg)
    roles = roles_from_header()

    try:
        lean, recolor = partset_extras(cfg)
        cut = Cutter(species, cfg)
        print(f"{species}: scale {cut.S:.4f}, palette {len(cut.pal)} colours, reference {cut.ref_name}.png"
              + (f", split {cut.split}" if cut.split != "outline" else ""))
        if register:
            for n in register:
                cut.src(n)
                s, dx, dy, sc = cut.reg_info[n]
                print(f"  register {n:12s} scale {s:.3f} shift ({dx:+d},{dy:+d})  " + (f"score {100 * sc:.1f}%" if sc is not None else "(fixed by [register])"))
            return 0
        for role, spec in cut.parts_cfg.items():
            if role not in roles:
                raise CutError(f"unknown role {role!r} (roles are listed in src/rig/part_role.h)")
        parts, first_body_row = cut.cut()
        props = []
        for spec in cfg.get("prop", []):
            if any(p["role"] == spec.get("role") for p in props):
                raise CutError(f"prop {spec.get('role')!r} listed twice")
            props.append({"role": spec["role"], "source": spec.get("source", ""),
                          "rgba": cut_prop(species, spec)})
    except CutError as e:
        print(f"error: {e} -- nothing written", file=sys.stderr)
        return 1

    for n in sorted(cut.reg_info):
        s, dx, dy, sc = cut.reg_info[n]
        print(f"  register {n:12s} scale {s:.3f} shift ({dx:+d},{dy:+d})  " + (f"score {100 * sc:.1f}%" if sc is not None else "(fixed by [register])"))
    if getattr(cut, "neck_cut_y", None) is not None:
        print(f"  neck split at source row {cut.neck_cut_y}")

    ram = total = 0
    print(f"  {'role':14s} {'source':10s} {'pos':>9s} {'size':>8s} {'bytes':>7s}  tier")
    for r in roles:
        if r not in parts:
            continue
        p = parts[r]
        p["data"] = rgb565a8(p["rgba"])
        n = len(p["data"])
        total += n
        if p["ram"]:
            ram += padded(n)
        h, w = p["rgba"].shape[:2]
        extra = ""
        if p["method"] == "appendage":
            extra = "  at rest" if p["rest"] else "  tic only"
            if p.get("tic_match") is not None or p["tic"] != (0, 0):
                extra += f", tic ({p['tic'][0]:+d},{p['tic'][1]:+d})"
                if p.get("tic_match") is not None:
                    extra += f" {100 * p['tic_match']:.0f}% match"
        print(f"  {r:14s} {p['source']:10s} ({p['x']:3d},{p['y']:3d}) {w:3d}x{h:3d}  {n:7d}  "
              f"{'RAM' if p['ram'] else 'flash'}{extra}")
    arena = cfg["arena_bytes"]
    print(f"  RAM tier {ram} B (padded) of {arena} B arena, {arena - ram} B free; "
          f"flash-only {total - sum(len(p['data']) for p in parts.values() if p['ram'])} B; "
          f"total {total} B = {total / 1024:.1f} KiB")
    prop_bytes = 0
    for p in props:
        p["data"] = rgb565a8(p["rgba"])
        prop_bytes += len(p["data"])
        h, w = p["rgba"].shape[:2]
        print(f"  prop {p['role']:9s} {w:3d}x{h:3d}  {len(p['data']):7d} B  "
              f"(objects/{p['source'] or ('beach_ball' if p['role'] == 'ball' else p['role'])}.png)")
    if props:
        print(f"  props total {prop_bytes} B = {prop_bytes / 1024:.1f} KiB")
    if lean or recolor[1]:
        print(f"  leanPx {lean or '(rig default)'}; sick "
              + (f"recolor 0x{recolor[0]:06x} opa {recolor[1]}" if recolor[1] else "overlay"))

    look = cut.look_ranges(parts)
    for k in ("l", "r"):
        L_, R_, U_, D_ = look[k]
        print(f"  look range {k}: left {L_} right {R_} up {U_} down {D_}")

    b, hd = parts["body"], parts["head"]
    bh, bw = b["rgba"].shape[:2]
    hh, hw = hd["rgba"].shape[:2]
    anchors = {"feet": (b["x"] + bw // 2, b["y"] + bh), "neck": (hd["x"] + hw // 2, first_body_row),
               "box_feet": tuple(cfg.get("box_feet", [-1, -1]))}
    print(f"  feet {anchors['feet']}  neck {anchors['neck']}  box feet {anchors['box_feet']}")

    # recomposite check: grown-up, eyes centred, smile vs the voted reference
    # (+ the appendages drawn at rest, behind the head / body like the rig)
    ow, oh, _, _ = cut.grid()
    canvas = Image.new("RGBA", (ow, oh), PREVIEW_BG)
    rest = [r for r in roles if r in parts and parts[r].get("rest")]
    order = ([r for r in rest if parts[r]["attach"] == "body"] + ["body"]
             + [r for r in rest if parts[r]["attach"] == "head"]
             + ["head", "pupil_l", "pupil_r", "mouth_smile"])
    for r in order:
        canvas.alpha_composite(Image.fromarray(parts[r]["rgba"]), (parts[r]["x"], parts[r]["y"]))
    ref = Image.fromarray(cut.to_rgba(cut.voted_labels(cut.ref_name), np.ones((oh, ow), bool)))
    bg = Image.new("RGBA", ref.size, PREVIEW_BG)
    bg.alpha_composite(ref)
    diff = int((np.abs(np.array(canvas)[..., :3].astype(int) - np.array(bg)[..., :3].astype(int))
                .sum(-1) > 0).sum())
    print(f"  recomposite vs voted {cut.ref_name}.png: {diff} px differ")

    if ram > arena:
        print(f"error: RAM-tier parts are {ram} B, {ram - arena} B over the {arena} B arena "
              f"-- nothing written", file=sys.stderr)
        return 1
    stats = {"species": species, "ram": ram, "parts": total, "props": prop_bytes, "arena": arena}
    if dry_run:
        print("dry run: nothing written")
        return stats

    h_text, c_text = emit(species, roles, parts, anchors, look, ram, total, config_rel, lean, recolor)
    ART_DIR.mkdir(parents=True, exist_ok=True)
    (ART_DIR / f"{species}_parts.h").write_text(h_text)
    (ART_DIR / f"{species}_parts.c").write_text(c_text)
    wrote = f"src/art/{species}_parts.{{c,h}}"
    if props:
        ph, pc, _ = emit_props(species, props, config_rel)
        (ART_DIR / f"{species}_props.h").write_text(ph)
        (ART_DIR / f"{species}_props.c").write_text(pc)
        wrote += f", src/art/{species}_props.{{c,h}}"
    prev = cut.src_dir / ".parts"
    prev.mkdir(exist_ok=True)
    for r, p in parts.items():
        Image.fromarray(p["rgba"]).save(prev / f"{r}.png")
    for p in props:
        ph_, pw_ = p["rgba"].shape[:2]
        Image.fromarray(p["rgba"]).resize((pw_ * 4, ph_ * 4), Image.NEAREST).save(prev / f"prop_{p['role']}.png")
    canvas.resize((ow * 4, oh * 4), Image.NEAREST).save(prev / "_recomposite.png")
    # Variant bodies under the base head, with the head bobbed 2 px up (the
    # breathing peak): the neck fill must leave no gap under the chin.
    for r, p in parts.items():
        if p["method"] != "variant_body":
            continue
        comp = Image.new("RGBA", (ow, oh), PREVIEW_BG)
        comp.alpha_composite(Image.fromarray(p["rgba"]), (p["x"], p["y"]))
        # (a resting tail hides during the kick; resting ears stay with the head)
        for f in ([r for r in rest if parts[r]["attach"] == "head"]
                  + ["head", "pupil_l", "pupil_r", "mouth_smile"]):
            comp.alpha_composite(Image.fromarray(parts[f]["rgba"]), (parts[f]["x"], parts[f]["y"] - 2))
        comp.resize((ow * 4, oh * 4), Image.NEAREST).save(prev / f"_{r}_bob.png")
    # The rest pose with the head bobbed 2 px up (line / neck split, or any
    # rest appendage): the overlap band / join fill must leave no gap.
    if cut.split != "outline" or rest:
        comp = Image.new("RGBA", (ow, oh), PREVIEW_BG)
        for r in order:
            dy = -2 if parts[r]["attach"] == "head" else 0
            comp.alpha_composite(Image.fromarray(parts[r]["rgba"]), (parts[r]["x"], parts[r]["y"] + dy))
        comp.resize((ow * 4, oh * 4), Image.NEAREST).save(prev / "_bob.png")
    # Every appendage at its tic offset (ears up, tail flick): no hole behind it.
    tics = [r for r in roles if r in parts and parts[r]["method"] == "appendage"
            and not (r == "tail" and "tail_alt" in parts)]     # the alt tail replaces it
    if tics:
        comp = Image.new("RGBA", (ow, oh), PREVIEW_BG)
        for r in ([r for r in tics if parts[r]["attach"] == "body"] + ["body"]
                  + [r for r in tics if parts[r]["attach"] == "head"]
                  + ["head", "pupil_l", "pupil_r", "mouth_smile"]):
            p = parts[r]
            dx, dy = p.get("tic", (0, 0))
            comp.alpha_composite(Image.fromarray(p["rgba"]), (p["x"] + dx, p["y"] + dy))
        comp.resize((ow * 4, oh * 4), Image.NEAREST).save(prev / "_tic.png")
    bg.resize((ow * 4, oh * 4), Image.NEAREST).save(prev / "_reference.png")
    print(f"wrote {wrote} and img/{species}/.parts/")
    return stats


def main(argv=None):
    ap = argparse.ArgumentParser(description="Cut a species' poses into rig parts.")
    ap.add_argument("species", help="a species with tools/parts/<species>.toml, or `all`")
    ap.add_argument("--config", help="cut config (default tools/parts/<species>.toml)")
    ap.add_argument("--dry-run", action="store_true", help="print the table, write nothing")
    ap.add_argument("--register", nargs="+", metavar="POSE",
                    help="only register these poses and print their alignment")
    args = ap.parse_args(argv)

    if args.species != "all":
        cfg_path = Path(args.config) if args.config else PARTS_DIR / f"{args.species}.toml"
        res = cut_species(args.species, cfg_path, args.dry_run, args.register)
        return res if isinstance(res, int) else 0

    if args.config or args.register:
        print("error: `all` cuts every tools/parts/*.toml; --config / --register take one species",
              file=sys.stderr)
        return 2
    rows, failed = [], []
    for cfg_path in sorted(PARTS_DIR.glob("*.toml")):
        res = cut_species(cfg_path.stem, cfg_path, args.dry_run)
        if isinstance(res, int):
            failed.append(cfg_path.stem)
        else:
            rows.append(res)
        print()
    print(f"  {'species':10s} {'RAM tier':>9s} {'parts':>9s} {'props':>8s} {'flash':>9s}")
    total = 0
    for r in rows:
        flash = r["parts"] + r["props"]
        total += flash
        print(f"  {r['species']:10s} {r['ram']:9d} {r['parts']:9d} {r['props']:8d} {flash:9d}")
    report_budget(total)
    if failed:
        print(f"error: {', '.join(failed)} failed (see above)", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
