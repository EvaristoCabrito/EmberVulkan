"""The arcane spells' texture kit, in greys (the purple comes later, in the shader: vfx.hlsl arcaneRamp, the gradient map).

Writes content/fx/arcane-kit/:

  smoke-512.png        "magic smoke": a twisted, swirling noise; the body of the energy, the uv distortion      tiles
  cells-512.png        Voronoi cells: cracks of energy, a crystal's look                                          tiles
  trail-1024x256.png   a horizontal trail: streaks and ribbons                                                     tiles sideways
  rune-band-1024x256.png  eight runes between two fine lines: a ring of runes round a body (a 3D band)          tiles sideways
  rune-circle-1024.png a circle of runes (rings, hexagram, marks)                                                 no repeat
  runes-sheet-1024.png sixteen loose runes, 4 x 4                                                                 no repeat
  flare-256.png        a star with rays: cores, flashes
  ring-512.png         a shockwave ring
  radial-256.png       a soft radial gradient: the shape mask for nearly everything
  arcane-kit.png       what the game loads, four of them in one image (512 x 512): R smoke, G cells, B rune band, A trail
  preview.png          every texture through the purple ramp, to judge it before calling it done

Rules kept (the user's brief, 2026-11-27): greys only; high contrast, a lot of pure black with fine white detail; nothing
touches the image's edge unless it tiles; test through the ramp.

  python -I tools/scripts/fx/arcane_textures.py
"""
import math
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
OUT = os.path.join(ROOT, "content", "fx", "arcane-kit")
RNG = np.random.default_rng(20261127)


def perlin(x, y, px, py, seed):
    """Gradient noise at (x, y), repeating every px, py lattice cells. 0..1."""
    g = np.random.default_rng(seed).uniform(0.0, 2.0 * np.pi, (py, px))
    x0, y0 = np.floor(x).astype(int), np.floor(y).astype(int)
    fx, fy = x - x0, y - y0

    def corner(ix, iy, dx, dy):
        a = g[iy % py, ix % px]
        return np.cos(a) * dx + np.sin(a) * dy

    u, v = fx * fx * fx * (fx * (fx * 6 - 15) + 10), fy * fy * fy * (fy * (fy * 6 - 15) + 10)
    top = corner(x0, y0, fx, fy) * (1 - u) + corner(x0 + 1, y0, fx - 1, fy) * u
    bottom = corner(x0, y0 + 1, fx, fy - 1) * (1 - u) + corner(x0 + 1, y0 + 1, fx - 1, fy - 1) * u
    return np.clip((top * (1 - v) + bottom * v) * 0.7071 + 0.5, 0.0, 1.0)


def fbm(x, y, px, py, octaves, seed):
    """x, y in 0..1 over one tile; px, py lattice cells in the first octave."""
    total, amp, norm = 0.0, 1.0, 0.0
    for o in range(octaves):
        k = 2 ** o
        total = total + amp * perlin(x * px * k, y * py * k, px * k, py * k, seed + 31 * o)
        norm += amp
        amp *= 0.5
    return total / norm


def grid(w, h):
    y, x = np.mgrid[0:h, 0:w]
    return (x + 0.5) / w, (y + 0.5) / h


def levels(a, lo, hi, gamma=1.0):
    return np.clip((a - lo) / (hi - lo), 0.0, 1.0) ** gamma


def smoke(n=512):
    x, y = grid(n, n)
    # the swirl: the noise read where two other noises push it (all three repeat, so the result does)
    wx = fbm(x, y, 3, 3, 3, 11) - 0.5
    wy = fbm(x, y, 3, 3, 3, 12) - 0.5
    sx, sy = x + wx * 0.55, y + wy * 0.55
    wx2 = fbm(sx, sy, 4, 4, 3, 13) - 0.5
    wy2 = fbm(sx, sy, 4, 4, 3, 14) - 0.5
    body = fbm(sx + wx2 * 0.3, sy + wy2 * 0.3, 4, 4, 5, 15)
    ridge = 1.0 - np.abs(2.0 * fbm(sx - wy2 * 0.35, sy + wx2 * 0.35, 5, 5, 4, 16) - 1.0)  # fine bright filaments
    return np.clip(levels(body, 0.42, 0.78, 1.6) * 0.75 + levels(ridge, 0.8, 1.0, 2.2) * levels(body, 0.3, 0.6) * 0.7, 0.0, 1.0)


def cells(n=512, side=5):
    # one point in every square of a side x side lattice, moved about inside it: no two points on top of each other
    pts = [((i + RNG.uniform(0.12, 0.88)) / side, (j + RNG.uniform(0.12, 0.88)) / side) for j in range(side) for i in range(side)]
    x, y = grid(n, n)
    f1 = np.full((n, n), 9.0)
    f2 = np.full((n, n), 9.0)
    for px, py in pts:
        for ox in (-1, 0, 1):
            for oy in (-1, 0, 1):
                d = np.hypot(x - px - ox, y - py - oy)
                f2 = np.where(d < f1, f1, np.minimum(f2, d))
                f1 = np.minimum(f1, d)
    edge = f2 - f1
    crack = 1.0 - levels(edge, 0.0, 0.035)            # the thin bright crack
    glow = (1.0 - levels(edge, 0.0, 0.16)) ** 2 * 0.3  # a little light bleeding off it
    return np.clip(crack ** 1.5 + glow, 0.0, 1.0)


def trail(w=1024, h=256):
    x, y = grid(w, h)
    wob = fbm(x, y, 4, 2, 3, 21) - 0.5
    long_streaks = 1.0 - np.abs(2.0 * fbm(x, y + wob * 0.25, 3, 10, 4, 22) - 1.0)
    fine = 1.0 - np.abs(2.0 * fbm(x, y + wob * 0.15, 6, 24, 3, 23) - 1.0)
    breaks = levels(fbm(x, y, 5, 2, 3, 24), 0.35, 0.6)
    across = np.clip(1.0 - np.abs(y - 0.5) * 2.0, 0.0, 1.0)
    profile = across ** 1.6
    core = np.exp(-((y - 0.5 + wob * 0.12) / 0.045) ** 2)
    a = (levels(long_streaks, 0.72, 1.0, 1.8) * 0.8 + levels(fine, 0.86, 1.0, 2.0) * 0.5) * breaks * profile + core * 0.85 * (0.55 + 0.45 * breaks)
    return np.clip(a * levels(across, 0.0, 0.12), 0.0, 1.0)


def rune_strokes(draw, cx, cy, size, width, rng, turn=0.0):
    """One rune: straight strokes between the points of a 3 x 4 lattice, a stem always there; angular, like carved marks.
    `turn`: radians it is turned by round its middle."""
    cols, rows = 3, 4
    ct, st = math.cos(turn), math.sin(turn)
    local = [((i - 1) * size * 0.34, (j - 1.5) * size * 0.3) for j in range(rows) for i in range(cols)]
    pts = [(cx + lx * ct - ly * st, cy + lx * st + ly * ct) for lx, ly in local]
    stem = int(rng.integers(0, cols))
    draw.line([pts[stem], pts[stem + cols * (rows - 1)]], fill=255, width=width)
    for _ in range(int(rng.integers(2, 5))):
        a = int(rng.integers(0, len(pts)))
        b = int(rng.integers(0, len(pts)))
        if a == b or abs(a % cols - b % cols) + abs(a // cols - b // cols) > 3:
            continue
        draw.line([pts[a], pts[b]], fill=255, width=width)
    if rng.random() < 0.4:
        r = size * 0.07
        p = pts[int(rng.integers(0, len(pts)))]
        draw.ellipse([p[0] - r, p[1] - r, p[0] + r, p[1] + r], outline=255, width=max(1, width // 2))


def soft(img, size, glow=0.012):
    """Supersampled drawing -> the final size, crisp lines with a faint halo."""
    small = img.resize(size, Image.LANCZOS)
    halo = small.filter(ImageFilter.GaussianBlur(max(size) * glow))
    return np.clip(np.asarray(small, np.float32) / 255.0 + np.asarray(halo, np.float32) / 255.0 * 0.45, 0.0, 1.0)


def rune_band(w=1024, h=256, ss=4):
    img = Image.new("L", (w * ss, h * ss), 0)
    d = ImageDraw.Draw(img)
    rng = np.random.default_rng(31)
    W, H = w * ss, h * ss
    for yy in (0.2, 0.8):
        d.line([(0, H * yy), (W, H * yy)], fill=255, width=ss * 3)
    for yy in (0.14, 0.86):
        d.line([(0, H * yy), (W, H * yy)], fill=150, width=ss)
    n = 8
    for i in range(n):
        cx = (i + 0.5) * W / n
        rune_strokes(d, cx, H * 0.5, H * 0.52, ss * 5, rng)
        for yy0, yy1 in ((0.2, 0.26), (0.74, 0.8)):  # a tick between runes (drawn on the seam between cells; it repeats)
            d.line([(i * W / n, H * yy0), (i * W / n, H * yy1)], fill=255, width=ss * 3)
    a = soft(img, (w, h), 0.01)
    y = (np.arange(h) + 0.5) / h
    return a * levels(1.0 - np.abs(y - 0.5) * 2.0, 0.0, 0.14)[:, None]


def rune_circle(n=1024, ss=3):
    S = n * ss
    img = Image.new("L", (S, S), 0)
    d = ImageDraw.Draw(img)
    c = S / 2
    rng = np.random.default_rng(41)

    def ring(r, width, fill=255):
        d.ellipse([c - r * c, c - r * c, c + r * c, c + r * c], outline=fill, width=width)

    ring(0.9, ss * 5), ring(0.86, ss * 2, 170), ring(0.68, ss * 3), ring(0.36, ss * 3), ring(0.32, ss, 170), ring(0.1, ss * 3)
    for k in range(2):  # the hexagram: two triangles
        pts = [(c + math.cos(math.radians(90 + 180 * k + 120 * i)) * 0.68 * c, c - math.sin(math.radians(90 + 180 * k + 120 * i)) * 0.68 * c) for i in range(3)]
        d.line(pts + [pts[0]], fill=255, width=ss * 4)
    for i in range(72):  # marks round the rim, a long one every sixth
        a = math.radians(i * 5)
        r0 = 0.86 if i % 6 else 0.82
        d.line([(c + math.cos(a) * r0 * c, c + math.sin(a) * r0 * c), (c + math.cos(a) * 0.9 * c, c + math.sin(a) * 0.9 * c)], fill=255, width=ss * 2)
    for i in range(12):  # twelve runes between the rings, each with its foot to the middle
        a = math.radians(i * 30 + 15)
        rune_strokes(d, c + math.cos(a) * 0.77 * c, c + math.sin(a) * 0.77 * c, 0.13 * c, ss * 3, rng, a + math.pi / 2)
    for i in range(6):  # small circles on the hexagram's points
        a = math.radians(30 + 60 * i)
        r = 0.035 * c
        p = (c + math.cos(a) * 0.5 * c, c + math.sin(a) * 0.5 * c)
        d.ellipse([p[0] - r, p[1] - r, p[0] + r, p[1] + r], outline=255, width=ss * 2)
    return soft(img, (n, n), 0.006)


def runes_sheet(n=1024, ss=3):
    S = n * ss
    img = Image.new("L", (S, S), 0)
    d = ImageDraw.Draw(img)
    rng = np.random.default_rng(51)
    for j in range(4):
        for i in range(4):
            rune_strokes(d, (i + 0.5) * S / 4, (j + 0.5) * S / 4, S / 4 * 0.62, ss * 6, rng)
    return soft(img, (n, n), 0.006)


def radial(n=256):
    x, y = grid(n, n)
    r = np.hypot(x - 0.5, y - 0.5) * 2.0
    return np.clip(1.0 - r, 0.0, 1.0) ** 2


def flare(n=256):
    x, y = grid(n, n)
    dx, dy = (x - 0.5) * 2.0, (y - 0.5) * 2.0
    r = np.hypot(dx, dy)
    a = np.exp(-(r / 0.16) ** 2) + 0.35 * np.exp(-(r / 0.4) ** 2)
    for ang, length, thick in ((0, 1.0, 0.012), (90, 1.0, 0.012), (45, 0.6, 0.008), (135, 0.6, 0.008)):
        ca, sa = math.cos(math.radians(ang)), math.sin(math.radians(ang))
        along, across = dx * ca + dy * sa, -dx * sa + dy * ca
        a = a + np.exp(-(across / thick) ** 2) * np.clip(1.0 - np.abs(along) / length, 0.0, 1.0) ** 2 * 0.9
    return np.clip(a * levels(1.0 - r, 0.0, 0.1), 0.0, 1.0)


def ring(n=512):
    x, y = grid(n, n)
    dx, dy = (x - 0.5) * 2.0, (y - 0.5) * 2.0
    r = np.hypot(dx, dy)
    ang = np.arctan2(dy, dx) / (2.0 * np.pi) + 0.5
    torn = fbm(ang, r * 0.5, 12, 2, 3, 61)  # the ring's edge torn round its angle (ang repeats, so no seam)
    front = np.exp(-((r - 0.8) / 0.02) ** 2)
    wake = np.clip((r - 0.45) / 0.35, 0.0, 1.0) ** 3 * (r < 0.8) * levels(torn, 0.35, 0.75) * 0.6
    return np.clip(front * (0.6 + 0.4 * levels(torn, 0.3, 0.6)) + wake, 0.0, 1.0) * levels(1.0 - r, 0.0, 0.08)


def ramp(v):
    """vfx.hlsl arcaneRamp."""
    def ss(a, b, t):
        t = np.clip((t - a) / (b - a), 0.0, 1.0)
        return (t * t * (3 - 2 * t))[..., None]
    c = np.array([0.04, 0.0, 0.10]) * (1 - ss(0.0, 0.3, v)) + np.array([0.26, 0.05, 0.55]) * ss(0.0, 0.3, v)
    c = c * (1 - ss(0.3, 0.58, v)) + np.array([0.85, 0.16, 0.82]) * ss(0.3, 0.58, v)
    c = c * (1 - ss(0.58, 0.8, v)) + np.array([1.0, 0.56, 0.92]) * ss(0.58, 0.8, v)
    return c * (1 - ss(0.8, 1.0, v)) + np.array([1.0, 0.95, 1.0]) * ss(0.8, 1.0, v)


def save(name, a):
    Image.fromarray((np.clip(a, 0.0, 1.0) * 255.0 + 0.5).astype(np.uint8), "L").save(os.path.join(OUT, name), optimize=True)
    print(f"{name}: {a.shape[1]}x{a.shape[0]}, black {np.mean(a < 0.04) * 100:.0f}%, bright {np.mean(a > 0.8) * 100:.1f}%")


def main():
    os.makedirs(OUT, exist_ok=True)
    kit = {"smoke-512.png": smoke(), "cells-512.png": cells(), "trail-1024x256.png": trail(), "rune-band-1024x256.png": rune_band(),
           "rune-circle-1024.png": rune_circle(), "runes-sheet-1024.png": runes_sheet(), "flare-256.png": flare(), "ring-512.png": ring(),
           "radial-256.png": radial()}
    for name, a in kit.items():
        save(name, a)

    def to512(a):
        return np.asarray(Image.fromarray((a * 255.0 + 0.5).astype(np.uint8), "L").resize((512, 512), Image.LANCZOS), np.uint8)
    packed = np.dstack([to512(kit["smoke-512.png"]), to512(kit["cells-512.png"]), to512(kit["rune-band-1024x256.png"]), to512(kit["trail-1024x256.png"])])
    Image.fromarray(packed, "RGBA").save(os.path.join(OUT, "arcane-kit.png"))
    print("arcane-kit.png: 512x512, R smoke, G cells, B rune band, A trail")

    # the preview: each texture through the ramp, the tiling ones twice side by side (a seam would show in the middle)
    cell, pad = 384, 12
    names = list(kit)
    sheet = Image.new("RGB", (3 * (cell + pad) + pad, 3 * (cell + pad) + pad), (10, 4, 18))
    for i, name in enumerate(names):
        a = kit[name]
        if "512" in name and name.split("-")[0] in ("smoke", "cells"):
            a = np.tile(a, (2, 2))
        elif "1024x256" in name:
            a = np.tile(a, (4, 2))[:, : a.shape[1] * 2]
        rgb = Image.fromarray((np.clip(ramp(a) * (0.25 + 0.75 * levels(a, 0.0, 0.2)[..., None]), 0.0, 1.0) * 255.0).astype(np.uint8), "RGB").resize((cell, cell), Image.LANCZOS)
        sheet.paste(rgb, (pad + (i % 3) * (cell + pad), pad + (i // 3) * (cell + pad)))
    sheet.save(os.path.join(OUT, "preview.png"))
    print("preview.png")


if __name__ == "__main__":
    main()
