"""Video -> sprite, step 2: a hero's clips from the matted video frames (video_matte.py), at the video's own resolution.

Reads a cut spec (e.g. content/sprites/voss-veo/cut.json) and for every clip writes
<spec dir>/<clip>-<version>/<clip>-N.png (N from 1, straight alpha, every native frame of the clip's stretch) and
<spec dir>/cut-result.json (per clip: frames, frame time, nat, crop, box, impact share; for content/sprite-overrides.json).

Per frame:
- the backdrop is unmixed from the soft edges and the glows: frame = a * figure + (1 - a) * backdrop, with the backdrop
  taken from the stretch's own frames where the matte is clear (median, a smooth 1/8-size plate); else the dark grey
  studio wall shows as a halo round the robe and inside the purple / white light;
- matte noise under 3% is dropped;
- no resampling: frames are only cut and moved by whole pixels;
- "stand" clips (idle, cast, strikes): the camera is locked, so every frame keeps the video's own place (the clip's
  median boot row is its feet line; a fall with `standUntil` takes the line and the height from its standing frames only);
  a loop with loopMin / loopMax is a hard cut at the stretch's best seam, like the
  walks (the user, 2026-10-19: no blend, no interpolation; the old `crossfade` blend is kept only for old specs);
- "walk" clips: each frame moved sideways so the body (hood + chest) stays put, and up / down so the boot on the ground
  sits on one line (lowest row of a solid boot 16 rows tall, the robe's thin tatters do not count); the loop is the
  stretch's best seam after that alignment (searched between loopMin and loopMax frames).
The world size: each video is framed its own way, so each clip's median hood top (the first row 61 px wide: not the
staff's orb or spikes) to boot row is `figureUnits` tall: the hero stands as tall in every clip and as his other art.

    python -I tools/scripts/sprites/video_sprite.py content/sprites/voss-veo/cut.json [--only clip,clip]
"""
import argparse
import importlib.util
import json
import os

import numpy as np
from PIL import Image, ImageFilter


def post_reduce_light(frames):
    """Opt-in exposure correction on the finished reduced images.

    One scalar gain per frame in linear light preserves chromaticity, alpha,
    geometry and timing. Use the same opaque output samples as ETAPA 6. Solve
    against the actual 8-bit output rather than oscillating across a rounding
    threshold; the reference stays as close as possible to the loop mean.
    """
    weights = np.array([0.2126, 0.7152, 0.0722])

    def linear(v):
        v = v / 255.0
        return np.where(v <= 0.04045, v / 12.92, ((v + 0.055) / 1.055) ** 2.4)

    def encoded(v):
        return np.where(v <= 0.0031308, v * 12.92, 1.055 * np.clip(v, 0, 1) ** (1 / 2.4) - 0.055)

    samples = [linear(f[::2, ::2, :3][f[::2, ::2, 3] >= 250].astype(np.float64)) for f in frames]
    if not samples or any(not len(s) for s in samples):
        raise ValueError("postReduceLight requires opaque figure pixels in every frame")
    means = np.array([float((s @ weights).mean()) for s in samples])
    if np.any(means <= 0):
        raise ValueError("postReduceLight cannot calibrate an empty/black frame")

    def solve(sample, target, mean):
        lo, hi = max(0.1, target / mean * 0.9), target / mean * 1.1
        best = (float("inf"), 1.0, mean)
        for _ in range(20):
            gain = (lo + hi) / 2
            quantized = np.clip(encoded(sample * gain) * 255 + 0.5, 0, 255).astype(np.uint8)
            value = float((linear(quantized) @ weights).mean())
            candidate = (abs(value - target), gain, value)
            if candidate[0] < best[0]:
                best = candidate
            if value < target:
                lo = gain
            else:
                hi = gain
        return best[1], best[2]

    first_gain, target = solve(samples[0], float(means.mean()), means[0])
    gains = [first_gain] + [solve(s, target, mean)[0] for s, mean in zip(samples[1:], means[1:])]
    output = []
    for frame, gain in zip(frames, gains):
        fixed = frame.copy()
        fixed[..., :3] = np.clip(encoded(linear(frame[..., :3].astype(np.float64)) * gain) * 255 + 0.5, 0, 255).astype(np.uint8)
        output.append(fixed)
    return output, {"method": "scalar linear exposure after reduction, 8-bit aware",
                    "gain": [round(float(min(gains)), 8), round(float(max(gains)), 8)],
                    "before": [round(float(means.min()), 8), round(float(means.max()), 8)],
                    "target": round(float(target), 8)}


def relight_existing(spec, result, here, version, only):
    """Version a requested post-reduction correction without recutting mattes."""
    module = importlib.util.spec_from_file_location("maior_loop", os.path.join(os.path.dirname(__file__), "maior_loop.py"))
    checker = importlib.util.module_from_spec(module)
    module.loader.exec_module(checker)
    for clip in spec["clips"]:
        if only and clip["clip"] not in only:
            continue
        if not clip.get("postReduceLight") or "scaleTo" not in clip:
            continue  # native art is kept byte-for-byte
        folder = os.path.join(here, f"{clip['clip']}-{version}")
        if os.path.exists(folder) and any(n.endswith(".png") for n in os.listdir(folder)):
            raise ValueError(f"Existing version preserved: {folder}")
        info = dict(result["clips"][clip["clip"]])
        frames = [np.asarray(Image.open(os.path.join(ROOT, info["pattern"].replace("{}", str(i + 1)))).convert("RGBA"))
                  for i in range(info["frames"])]
        frames, proof = post_reduce_light(frames)
        os.makedirs(folder, exist_ok=True)
        for i, frame in enumerate(frames):
            Image.fromarray(frame, "RGBA").save(os.path.join(folder, f"{clip['clip']}-{i + 1}.png"), compress_level=6)
        info["postReduceLight"] = dict(proof, sourcePattern=info["pattern"])
        info["pattern"] = os.path.relpath(os.path.join(folder, f"{clip['clip']}-{{}}.png"), ROOT).replace("\\", "/")
        info["loopCheck"] = checker.loop_check([f[::2, ::2] for f in frames])
        result["clips"][clip["clip"]] = info
        clip["version"] = version
        print(f"{clip['clip']}: postReduceLight {proof}; ETAPA 6 {info['loopCheck']}", flush=True)
    return result


def flat_regions(frames, parts):
    """Requested local exposure stabilization, before quality sampling.

    Scalar linear-light gain preserves hue and the moving folds' texture. Masks
    are limited to explicit video rectangles and exclusions; alpha is untouched.
    No clip uses this unless its own spec lists the requested regions.
    """
    from scipy import ndimage
    luma = np.array([0.2126, 0.7152, 0.0722])

    def linear(v):
        v = v.astype(np.float64) / 255.0
        return np.where(v <= 0.04045, v / 12.92, ((v + 0.055) / 1.055) ** 2.4)

    stats = []
    for part in parts:
        x0, y0, x1, y1 = part["region"]
        h, w = frames[0].shape[:2]
        if not (0 <= x0 < x1 <= w and 0 <= y0 < y1 <= h):
            raise ValueError(f"flatRegions outside video: {part['region']} / {w}x{h}")
        yy, xx = np.mgrid[y0:y1, x0:x1]
        feather = max(1.0, float(part.get("feather", 24)))
        exclude_feather = max(1.0, float(part.get("excludeFeather", feather)))
        window = np.clip(np.minimum.reduce([xx-x0+.5, x1-xx-.5, yy-y0+.5, y1-yy-.5]) / feather, 0, 1)
        for a, b, c, d in part.get("exclude", []):
            distance = np.maximum.reduce([a-xx, xx-c+1, b-yy, yy-d+1, np.zeros_like(xx)])
            window *= np.clip(distance / exclude_feather, 0, 1)
        masks, means = [], []
        for frame_index, f in enumerate(frames):
            px = f[y0:y1, x0:x1]
            sample = px[..., :3].astype(np.float32)
            r, g, b = sample[..., 0], sample[..., 1], sample[..., 2]
            selector = part.get("selector", "all")
            if selector == "hair":
                chosen = (r-b > 40) & (r > 70) & (r > g*1.15) & ((r+g+b)/3 < 170)
            elif selector == "red":
                chosen = (r > g*1.15) & (r > b*1.05) & (r > 20)
            elif selector == "all":
                chosen = np.ones(px.shape[:2], bool)
            else:
                raise ValueError(f"unknown flatRegions selector: {selector}")
            chosen &= px[..., 3] > 128
            mask = ndimage.gaussian_filter(chosen.astype(np.float32), 2.0) * window
            valid = (mask > .75) & (px[..., 3] >= 250)
            values = linear(px[..., :3][valid]) @ luma
            if len(values) < 50:
                raise ValueError(f"flatRegions too few solid pixels in {part.get('name', part['region'])}, frame {frame_index}")
            lo, hi = np.percentile(values, [10, 90])
            means.append(float(values[(values >= lo) & (values <= hi)].mean()))
            masks.append(mask)
        target = float(np.median(means))
        after, gains = [], []
        for f, mask, mean in zip(frames, masks, means):
            gain = target / max(mean, 1e-9)
            gains.append(gain)
            px = f[y0:y1, x0:x1]
            x = linear(px[..., :3])
            y = x * (1 + (gain-1)*mask[..., None])
            rgb = np.where(y <= .0031308, y*12.92, 1.055*np.clip(y, 0, 1)**(1/2.4)-.055).clip(0, 1)*255
            active = mask > 0
            px[..., :3][active] = rgb[active]
            valid = (mask > .75) & (px[..., 3] >= 250)
            values = linear(px[..., :3][valid]) @ luma
            lo, hi = np.percentile(values, [10, 90])
            after.append(float(values[(values >= lo) & (values <= hi)].mean()))
        stats.append({"name": part.get("name", "region"), "region": part["region"],
                      "before": [min(means), max(means)], "after": [min(after), max(after)],
                      "gain": [min(gains), max(gains)]})
    return stats


def despeck(px, max_area, min_gap):
    """`despeck` (the user, 2026-10-22, Slime36 / Slime64: "o pixel do lado direito do slime"): a speck of the matte floating on its
    own beside the body (smaller than `max_area` px and more than `min_gap` px from the body) is cleared, with its soft edge; drops
    touching or close to the body stay."""
    from scipy import ndimage
    solid = px[..., 3] > 20
    lab, n = ndimage.label(solid)
    if n < 2:
        return px
    sizes = ndimage.sum(solid, lab, range(1, n + 1))
    body = lab == (int(np.argmax(sizes)) + 1)
    gap = ndimage.distance_transform_edt(~body)
    out = px.copy()
    for i, s in enumerate(sizes):
        piece = lab == i + 1
        if s >= max_area or gap[piece].min() <= min_gap:
            continue
        halo = ndimage.binary_dilation(piece, iterations=3) & (px[..., 3] > 0) & ~body
        out[halo] = 0
    return out

def drop_loose(f, gap):
    """`dropLoose` (the user, 2026-11-20, Neera's remake: "make sure the arrow doesn't fluke in the end"): from the frame the arrow leaves
    the bow, only the body is kept (the largest piece of the matte and the pieces within `gap` px of it, with their soft edges); the
    video's own arrow flying off is cleared, the game's arrow flies in its place (the pose's `release`). Straight RGBA float."""
    from scipy import ndimage
    solid = f[..., 3] > 20
    lab, n = ndimage.label(solid)
    if n < 2:
        return f
    sizes = ndimage.sum(solid, lab, range(1, n + 1))
    body = lab == (int(np.argmax(sizes)) + 1)
    near = ndimage.distance_transform_edt(~body) <= gap
    keep = np.isin(lab, np.unique(lab[near & solid]))
    soft = ndimage.binary_dilation(keep, iterations=3)
    out = f.copy()
    out[~soft] = 0
    return out


ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
FPS = 24.0


def load_frames(src, first, last):
    rgb, alpha = [], []
    for i in range(first, last + 1):
        rgb.append(np.asarray(Image.open(os.path.join(src, f"src-{i:04d}.png")).convert("RGB")))
        alpha.append(np.asarray(Image.open(os.path.join(src, f"alpha-{i:04d}.png")).convert("L")))
    return np.stack(rgb), np.stack(alpha)


def load_sheet(sheet, first, last, rgb_from=None):
    """A clip from a sprite sheet (the user's art already cut out: straight alpha, a TexturePacker-style JSON beside it with
    "frames": {"frame_NNN": {"frame": {x, y, w, h}, "duration": ms}}): frames first..last (0-based, the JSON's own numbering),
    as float straight RGBA, and the frame time in ms (the JSON's median duration). Nothing is unmixed: the alpha is the art's.
    `rgb_from`: another picture of the same grid (the sheet's normal map, Hydra's "-normal-map.webp") gives the colour channels,
    the sheet its alpha, so the twin is cut exactly as the art."""
    path = os.path.join(ROOT, sheet)
    meta = json.load(open(os.path.splitext(path)[0] + ".json", encoding="utf-8"))["frames"]
    names = sorted(meta)
    img = np.asarray(Image.open(path).convert("RGBA"))
    if rgb_from:
        rgb = np.asarray(Image.open(os.path.join(ROOT, rgb_from)).convert("RGB"))
        if rgb.shape[:2] != img.shape[:2]:
            raise SystemExit(f"{rgb_from}: {rgb.shape[1]} x {rgb.shape[0]}, the sheet is {img.shape[1]} x {img.shape[0]}")
        img = np.dstack([rgb, img[..., 3]])
    frames, durs = [], []
    for name in names[first:last + 1]:
        r = meta[name]["frame"]
        frames.append(img[r["y"]:r["y"] + r["h"], r["x"]:r["x"] + r["w"]].astype(np.float32))
        durs.append(float(meta[name].get("duration", 1000.0 / FPS)))
    if len({f.shape for f in frames}) != 1:
        raise SystemExit(f"{sheet}: frames {first}..{last} differ in size")
    return frames, float(np.median(durs))


def edge_from_figure(f, solid=250.0, reach=3.0):
    """`edgeFromFigure` (the user, 2026-11-30, OldNeera's Hydra IdleV02: "i want to know where these white edges came from", "can you do
    a better job ?"): a Hydra sheet keeps, in its see-through edge pixels, the light colour of the wall it was cut from (OldNeera: edges
    ~165 grey around a ~40 dark figure), which the game draws as a white rim. Every pixel under `solid` alpha takes the colour of the
    nearest solid pixel of the figure (the clear ones too, so the GPU's filtering bleeds no other colour in); the alpha stays the art's,
    the solid pixels untouched. Only the rim within `reach` px of the solid figure: a thin see-through part of its own farther out (her
    light bowstring) keeps its colour."""
    from scipy import ndimage
    a = f[..., 3]
    core = a >= solid
    if not core.any() or core.all():
        return f
    dist, (iy, ix) = ndimage.distance_transform_edt(~core, return_indices=True)
    g = f.copy()
    soft = ~core & ((dist <= reach) | (a == 0))
    g[..., :3][soft] = f[..., :3][iy[soft], ix[soft]]
    return g


def light_wall(rgb, alpha, every=3):
    """The wall behind a light effect, full size: each pixel's median over the clip's frames where neither the figure (its matte grown
    7 px) nor a light is on it (the darker part of what was seen there: a spark passing is brighter than the wall); where the figure
    always stands, the nearest seen wall on the same row (the floor beside her)."""
    from scipy import ndimage
    idx = range(0, len(rgb), every)
    st = np.stack([np.asarray(rgb[i], np.float32) for i in idx])
    ok = np.stack([ndimage.maximum_filter(alpha[i], 15) < 8 for i in idx])
    lum = st.mean(-1)
    seen = np.where(ok, lum, np.nan)
    with np.errstate(all="ignore"):
        cut = np.nanpercentile(seen, 60, axis=0)
        ok &= lum <= cut[None] + 6
        wall = np.nanmedian(np.where(ok[..., None], st, np.nan), 0)
    for y in range(wall.shape[0]):
        row = wall[y]
        good = ~np.isnan(row[:, 0])
        if good.any() and not good.all():
            xs = np.nonzero(good)[0]
            near = xs[np.clip(np.searchsorted(xs, np.arange(len(row))), 0, len(xs) - 1)]
            row[~good] = row[near[~good]]
    with np.errstate(all="ignore"):
        return np.where(np.isnan(wall), np.nanmedian(wall.reshape(-1, 3), 0), wall).astype(np.float32)


def light_key(rgb, body, wall, key):
    """`lightKey`: light mixes over a wall like a screen (video = 1 - (1 - wall)(1 - light)), so the light is 1 - (1 - video) / (1 - wall):
    white where the video burns white, whatever the wall was; under `knee` (0.08) it is the video's grain, left out; `gain` (1 = as
    filmed). Drawn as a pixel whose colour is the light's own and whose alpha is its strength, so on any ground it shines as it did on
    the wall. The figure (`body`, straight RGBA 0..255 from the matte) is laid over the light."""
    knee, gain = float(key.get("knee", 0.08)), float(key.get("gain", 1.0))
    c = np.asarray(rgb, np.float32) / 255.0
    luma = np.array([0.2126, 0.7152, 0.0722], np.float32)
    # the strength from the brightness (per channel, a near-white wall made the grain of each channel burst into colour)
    y, wy = c @ luma, (wall / 255.0) @ luma
    ae = np.clip(1 - (1 - y) / np.maximum(1 - wy, 0.12), 0, 1)
    ae = np.clip((ae - knee) / (1 - knee) * gain, 0, 1)
    # its colour: half the hue of the light it adds over the wall (the gold of the rays), half the video's own hue there (white where
    # the video burns white), at full brightness
    add = np.clip(c - wall / 255.0, 0, 1)
    peak = add.max(-1, keepdims=True)
    hue_add = add / np.maximum(peak, 1e-3)
    hue_vid = c / np.maximum(c.max(-1, keepdims=True), 1e-3)
    w = 0.5 * np.clip((peak - 0.08) / 0.17, 0, 1)   # the added light's hue only where it is strong (a faint one is grain: blue specks)
    ce = (w * hue_add + (1 - w) * hue_vid) * 255.0
    ab = np.clip(body[..., 3] / 255.0, 0, 1)
    a = ab + ae * (1 - ab)
    col = (body[..., :3] * ab[..., None] + ce * (ae * (1 - ab))[..., None]) / np.maximum(a[..., None], 1e-3)
    return np.dstack([np.clip(col, 0, 255), a * 255.0]).astype(np.float32)


def backdrop_plate(rgb, alpha, step=8):
    """The wall behind the figure: per 1/8-size cell, the median colour of the frames where the matte is clear there."""
    n, h, w, _ = rgb.shape
    hs, ws = h // step, w // step
    small = rgb[:, :hs * step, :ws * step].reshape(n, hs, step, ws, step, 3).mean((2, 4))
    clear = alpha[:, :hs * step, :ws * step].reshape(n, hs, step, ws, step).max((2, 4)) < 8
    plate = np.full((hs, ws, 3), np.nan, np.float32)
    for y in range(hs):
        for x in range(ws):
            c = clear[:, y, x]
            if c.any():
                plate[y, x] = np.median(small[c, y, x], axis=0)
    # cells the figure never leaves: the nearest known cell along the row, else the column, else the wall's median
    known = ~np.isnan(plate[..., 0])
    fill = np.nanmedian(plate.reshape(-1, 3), axis=0)
    for y in range(hs):
        xs = np.nonzero(known[y])[0]
        for x in range(ws):
            if not known[y, x]:
                plate[y, x] = plate[y, xs[np.argmin(np.abs(xs - x))]] if len(xs) else fill
    img = Image.fromarray(np.clip(plate, 0, 255).astype(np.uint8)).resize((w, h), Image.BICUBIC)
    return np.asarray(img).astype(np.float32)


def unmix(rgb, alpha, plate):
    a = alpha.astype(np.float32) / 255.0
    a = np.where(a < 0.03, 0.0, a)
    c = rgb.astype(np.float32)
    fg = (c - (1.0 - a[..., None]) * plate) / np.maximum(a[..., None], 1e-3)
    fg = np.where(a[..., None] > 0.6, c, fg)  # solid inside: the frame's own pixels, untouched
    fg = np.clip(fg, 0, 255)
    return np.dstack([fg, a * 255.0]).astype(np.float32)


def edge_key(rgb, alpha, plate, solid=0.97, reach=10, minsep=40.0):
    """`edgeKey` (the user, 2026-11-09, Kael V3: "very large grey borders ... this cloak has the most grey"): the model's soft
    edge is a few px too wide round a dark figure on the light studio wall, so `unmix` turned wall into a pale rim (the cloak's
    edge and its tatters). Here each edge pixel is read against the two colours it lies between: F, the figure's own colour
    beside it (the solid inside, 7x7 mean, else the nearest solid pixel) and B, the wall plate. Its alpha is the pixel's share
    of the way from B to F (never more than the model's), its colour F blended toward the unmixed colour as it gets solid.
    Only within `reach` px of the solid figure and where F and B differ by more than `minsep` (the steel blade is near the wall's
    grey: the model's own edge kept there); the far soft bits (smoke, glows) as `unmix` has them. The solid inside untouched."""
    from scipy import ndimage
    a = alpha.astype(np.float32) / 255.0
    c = rgb.astype(np.float32)
    core = ndimage.binary_erosion(a >= solid, iterations=2)
    if not core.any():
        return unmix(rgb, alpha, plate)
    w = ndimage.uniform_filter(core.astype(np.float32), 7)
    F = np.dstack([ndimage.uniform_filter(c[..., k] * core, 7) for k in range(3)]) / np.maximum(w, 1e-6)[..., None]
    dist, (iy, ix) = ndimage.distance_transform_edt(~core, return_indices=True)
    F = np.where((w > 1e-3)[..., None], F, c[iy, ix])
    d = F - plate
    sep = np.sqrt((d * d).sum(-1))
    est = np.clip(((c - plate) * d).sum(-1) / np.maximum(sep * sep, 1.0), 0, 1)
    ok = (a < solid) & (a > 0) & (dist <= reach) & (sep > minsep)
    an = a.copy()
    an[ok] = np.minimum(a[ok], est[ok])
    an = np.where(an < 0.04, 0.0, an)
    un = np.clip((c - (1 - an[..., None]) * plate) / np.maximum(an[..., None], 1e-3), 0, 255)
    fg = np.where(ok[..., None], F * (1 - an[..., None]) + un * an[..., None], un)
    fg = np.where((a >= solid)[..., None], c, fg)
    fg = np.where((an <= 0)[..., None], 0, fg)
    return np.dstack([fg, an * 255.0]).astype(np.float32)


def edge_defringe(frame, plate, key):
    """`edgeDefringe` (the user, 2026-12-01, Salazar V2: "just look at all the white all over the edges"; "the videos were fine"): the
    matte gives the outer 1-3 px of the figure a high alpha where the pixel is still part the light studio wall, so a pale line runs
    round the staff, the robe and the hair. Within `reach` px of the outside (alpha < 0.5), each pixel is read as a mix of F, the
    figure's own colour just inside (the mean of the pixels `inside`..`inside`+6 px in, where the alpha is full) and the wall plate:
    its wall share t (the projection of pixel - F on wall - F, only where they differ by more than `minsep`) comes out of its alpha
    (alpha x (1 - t)) and its colour is unmixed from the wall. Everything deeper inside untouched. Off unless a set or clip asks."""
    from scipy import ndimage
    reach, inside, minsep = int(key.get("reach", 3)), int(key.get("inside", 3)), float(key.get("minsep", 30.0))
    f = frame.astype(np.float32).copy()
    a = f[..., 3] / 255.0
    c = f[..., :3]
    dist_out = ndimage.distance_transform_edt(a >= 0.5)
    ring = (dist_out >= inside) & (dist_out <= inside + 6) & (a >= 0.97)
    if not ring.any():
        return frame
    w = ndimage.uniform_filter(ring.astype(np.float32), 9)
    F = np.dstack([ndimage.uniform_filter(c[..., k] * ring, 9) for k in range(3)]) / np.maximum(w, 1e-6)[..., None]
    _, (iy, ix) = ndimage.distance_transform_edt(~ring, return_indices=True)
    F = np.where((w > 1e-3)[..., None], F, c[iy, ix])
    band = (a > 0) & (dist_out <= reach)
    d = plate - F
    sep2 = (d * d).sum(-1)
    t = np.clip(((c - F) * d).sum(-1) / np.maximum(sep2, 1.0), 0, 1)
    t = np.where(band & (sep2 > minsep * minsep), t, 0.0)
    an = a * (1 - t)
    col = np.clip((c - t[..., None] * plate) / np.maximum(1 - t, 0.05)[..., None], 0, 255)
    col = np.where((t > 0)[..., None], col, c)
    an = np.where(an < 0.04, 0.0, an)
    col = np.where((an <= 0)[..., None], 0, col)
    # `region` [x0, y0, x1, y1] in the matte's frame (the user, 2026-12-01, Kael's lightning: "just around the head dont touch the rest
    # it was very hard to get it like this"): only the pixels inside the box are cleaned; everything outside stays exactly as cut
    if "region" in key:
        x0, y0, x1, y1 = key["region"]
        m = np.zeros(a.shape, bool)
        m[max(0, y0):y1, max(0, x0):x1] = True
        an = np.where(m, an, a)
        col = np.where(m[..., None], col, c)
    return np.dstack([col, an * 255.0]).astype(np.float32)


def solid_body(rgb, alpha, plate, key):
    """`solidBody` (the user, 2026-11-26, the Familiar Radiante: "se eu ver mais uma bolha sumir, mais uma transparência"; "tudo faded";
    the old familiar4 he prefers is 17% half-clear against 30% in the remakes): a glass-like figure drawn as the video shows it, solid.
    The model's alpha ramped up: from `lo` it rises, from `hi` it is solid, so the see-through body is opaque with the video's own
    colour (the wall seen through the glass is part of the look) and only the outer edge stays soft. The small bright things the model
    drops or keeps faint (the orbs, the sparks): a top-hat on the frame's brightness (the frame minus its grey opening over `blob` px, so
    a light that spreads over the wall or the floor does not count) from `brightLow` to `brightHigh` levels is alpha too, within `near`
    px of the figure. The colour unmixed from the wall plate where the alpha is not full."""
    from scipy import ndimage
    a = alpha.astype(np.float32) / 255.0
    s = np.clip((a - key.get("lo", 0.04)) / (key.get("hi", 0.30) - key.get("lo", 0.04)), 0, 1)
    c = rgb.astype(np.float32)
    lum = c @ np.array([0.299, 0.587, 0.114], np.float32)
    blob = int(key.get("blob", 31))
    top = lum - ndimage.grey_opening(lum, size=(blob, blob))
    k = np.clip((top - key.get("brightLow", 14.0)) / (key.get("brightHigh", 50.0) - key.get("brightLow", 14.0)), 0, 1)
    near = ndimage.distance_transform_edt(alpha < 8) <= key.get("near", 250)
    an = np.maximum(s, np.where(near, k, 0)).astype(np.float32)
    an = np.where(an < 0.03, 0.0, an)
    un = np.clip((c - (1 - an[..., None]) * plate) / np.maximum(an[..., None], 1e-3), 0, 255)
    fg = np.where((an >= 0.999)[..., None], c, un)
    fg = np.where((an <= 0)[..., None], 0, fg)
    return np.dstack([fg, an * 255.0]).astype(np.float32)


def solid_parts(frame, key):
    """A clip's `solidParts` (the user, 2026-11-29, Neera's idle: "o arco e as flechas ... estão um pouco apagados, eu gostaria de um
    carinho especial nessas areas para ficarem mais nitidas"): thin things the matte keeps half see-through (the arrows in a quiver, a
    bow's string) made solid inside the given boxes only, the rest of the figure as cut. In each box (video pixels, [x0, y0, x1, y1])
    the alpha rises from `lo` and is full from `hi`; the colour stays the one the cut already unmixed from the wall, so nothing of the
    wall comes back with it."""
    out = frame.copy()
    lo, hi = key.get("lo", 0.08), key.get("hi", 0.5)
    for x0, y0, x1, y1 in key["regions"]:
        a = out[y0:y1, x0:x1, 3] / 255.0
        ramp = np.clip((a - lo) / (hi - lo), 0, 1)
        out[y0:y1, x0:x1, 3] = np.where(a > 0, np.maximum(a, ramp), 0) * 255.0
    return out


def wall_key(rgb, alpha, plate, key):
    """A clip's `wallKey` (the cast, 2026-10-20): inside a region of the video, whatever differs from the wall is figure too.
    The model drops a bright light against the dark wall as background and the staff's head with it (the cast's flash and
    burst); the video plate is no good there either (the head never leaves that spot, so its only "clear" frames are the
    broken ones). So each frame's wall is a smooth surface (a degree-4 polynomial, the studio backdrop's gradient) fitted
    to the sure wall outside the region, 20 px clear of anything the model kept; the difference from it, from `low` to
    `high`, is alpha (the staff, the burst, the light it throws), kept where it is more than the model's, faded out over
    `feather` px at the region's inner edges. Returns the alpha and the plate to unmix with."""
    x0, y0, x1, y1 = key["region"]
    h, w, _ = rgb.shape
    if key.get("localOnly"):
        # Same 41-pixel square maximum as PIL, for the explicitly local repair.
        # Existing wallKey clips retain their original implementation.
        from scipy.ndimage import maximum_filter
        far = maximum_filter(alpha > 4, size=41, mode="nearest") == 0
    else:
        far = np.asarray(Image.fromarray((alpha > 4).astype(np.uint8) * 255).filter(ImageFilter.MaxFilter(41))) == 0
    outside = np.ones((h, w), bool)
    outside[y0:y1, x0:x1] = False
    ys, xs = np.nonzero(far & outside)
    sel = np.random.default_rng(1).choice(len(ys), min(len(ys), 20000), replace=False)
    deg = 4

    def basis(y, x):
        u, v = x / w * 2 - 1, y / h * 2 - 1
        return np.stack([u ** i * v ** j for i in range(deg + 1) for j in range(deg + 1 - i)], -1)
    coef = np.linalg.lstsq(basis(ys[sel].astype(np.float64), xs[sel].astype(np.float64)),
                           rgb[ys[sel], xs[sel]].astype(np.float64), rcond=None)[0]
    gy, gx = np.mgrid[y0:y1, x0:x1]
    fit = (basis(gy.astype(np.float64), gx.astype(np.float64)) @ coef).astype(np.float32)
    d = np.abs(rgb[y0:y1, x0:x1].astype(np.float32) - fit).max(-1)
    k = np.clip((d - key["low"]) / (key["high"] - key["low"]), 0, 1)
    # the window: 1 inside, fading to 0 over `feather` px at every edge that is not the frame's own edge
    f = float(key["feather"])
    wx = np.minimum(1.0, np.minimum((gx - x0 + 0.5) / f if x0 > 0 else 1e9, (x1 - 0.5 - gx) / f if x1 < w else 1e9))
    wy = np.minimum(1.0, np.minimum((gy - y0 + 0.5) / f if y0 > 0 else 1e9, (y1 - 0.5 - gy) / f if y1 < h else 1e9))
    win = np.clip(np.minimum(wx, wy), 0, 1).astype(np.float32)
    a = alpha.copy()
    a[y0:y1, x0:x1] = np.maximum(alpha[y0:y1, x0:x1], np.round(k * win * 255).astype(np.uint8))
    p = plate.copy()
    p[y0:y1, x0:x1] = fit * win[..., None] + plate[y0:y1, x0:x1] * (1 - win[..., None])
    return a, p


def local_wall_key(rgb, alpha, plate, key, base):
    """Restore a named detail window while preserving the other edge treatment."""
    x0, y0, x1, y1 = key["region"]
    if key.get("preserveMatte"):
        # An approved original matte (Isolde V1): use the original unmix method
        # on this detail instead of letting edgeKey erode its fine metal edges.
        fixed = unmix(rgb[y0:y1, x0:x1], alpha[y0:y1, x0:x1], plate[y0:y1, x0:x1])
    else:
        a, p = wall_key(rgb, alpha, plate, key)
        sample = rgb[y0:y1, x0:x1].astype(np.float32)
        original = alpha[y0:y1, x0:x1].astype(np.float32)
        baseline = base[y0:y1, x0:x1, 3]
        difference = np.abs(sample-p[y0:y1, x0:x1]).max(-1)
        signal = np.clip((difference-key["low"])/(key["high"]-key["low"]), 0, 1)*255
        recovered = np.maximum(baseline, np.minimum(original, signal))
        recovered = np.where(original >= 16, recovered, baseline)
        fixed = unmix(rgb[y0:y1, x0:x1], recovered, p[y0:y1, x0:x1])
    out = base.copy()
    old = out[y0:y1, x0:x1]
    yy, xx = np.mgrid[y0:y1, x0:x1]
    feather = max(1.0, float(key["feather"]))
    h, w = alpha.shape
    wx = np.minimum((xx-x0+.5)/feather if x0 > 0 else 1e9, (x1-xx-.5)/feather if x1 < w else 1e9)
    wy = np.minimum((yy-y0+.5)/feather if y0 > 0 else 1e9, (y1-yy-.5)/feather if y1 < h else 1e9)
    weight = np.clip(np.minimum(wx, wy), 0, 1)[..., None]
    aa = old[..., 3:4]*(1-weight) + fixed[..., 3:4]*weight
    color = (old[..., :3]*old[..., 3:4]*(1-weight) + fixed[..., :3]*fixed[..., 3:4]*weight) / np.maximum(aa, 1e-6)
    old[..., :3] = np.where(aa > 0, color, 0)
    old[..., 3:4] = aa
    old[weight[..., 0] >= 1] = fixed[weight[..., 0] >= 1]
    return out


CAST_WORDS = ("cast", "spell")


def is_cast_clip(c):
    """The soft edge only where the user asked for it, clip by clip (`"edgeSoften": true` in that clip), never by itself (the user,
    2026-11-28: "que porra de suavizar, eu pedi em específico"): no clip gets it from its name."""
    return bool(c.get("edgeSoften", False))


def cut_sides(alpha, strong=128, run=12):
    """The sides where the matte's window (the video frame, or the matte's crop: the union of every frame's alpha) cuts the figure or
    its effect straight: in some frame at least `run` pixels of the window's outermost two lines are solid (alpha > `strong`). A thing
    that ends by itself inside the picture (a tentacle tip at its farthest reach, a cloud's soft rim) leaves at most a few faint pixels
    there; a cloud cut by the edge leaves a solid straight line. Returns (window x0, y0, x1, y1, {side: True}) or None."""
    any_a = alpha.max(0) > 8
    ys, xs = np.nonzero(any_a)
    if not len(xs):
        return None
    x0, x1, y0, y1 = int(xs.min()), int(xs.max()) + 1, int(ys.min()), int(ys.max()) + 1
    lines = {"left": alpha[:, y0:y1, x0:x0 + 2], "right": alpha[:, y0:y1, x1 - 2:x1],
             "top": alpha[:, y0:y0 + 2, x0:x1], "bottom": alpha[:, y1 - 2:y1, x0:x1]}
    sides = {s: bool(((v > strong).reshape(len(v), -1).sum(1) >= run).any()) for s, v in lines.items()}
    # the top and the bottom only at the picture's own edge: the floor line of feet, roots or a shell is flat and solid by nature (the
    # mattes' crops in this project are side crops, so a crop line is a left or right one)
    h, w = alpha.shape[1:]
    sides["top"] = sides["top"] and y0 == 0
    sides["bottom"] = sides["bottom"] and y1 == h
    return x0, y0, x1, y1, sides


def soften_edges(frames, alpha, band=0.04, grow=6):
    """`edgeSoften` (the user, 2026-11-28, the Carnivorous Plant's poison mist reaching both sides of the picture: "tem que ter uma
    maneira de suavizar as bordas ao invés de ter uma fumaça quadrada, isso seria útil em uma infinidade de castings"; "faz em todas as
    cenas de casting que chegam na borda, coloque no pipeline ... para nunca sair do padrão"): in a casting scene whose effect is cut
    straight by the picture's edge (cut_sides), the effect fades to nothing only right at that edge: in each frame, only the pixels within
    `band` of the video's height (~29 px at 720p, ~43 px at 1080p) of the very spots where the effect touches the edge in that frame;
    everything farther in keeps every pixel as drawn (the first version faded a wide strip measured from the figure's own box and took
    the Omnieye's whole body: "focado no centro da imagem ao invés das bordas", "estava literalmente pegando 100% de área"). Colour
    untouched, nothing resampled; only the alpha. Returns the sides softened."""
    found = cut_sides(alpha)
    if not found:
        return []
    x0, y0, x1, y1, sides = found
    sides = [s for s, on in sides.items() if on]
    if not sides:
        return []
    from scipy import ndimage
    h, w = alpha.shape[1:]
    f = max(8.0, band * h)
    lines = {"left": (slice(y0, y1), slice(x0, x0 + 2)), "right": (slice(y0, y1), slice(x1 - 2, x1)),
             "top": (slice(y0, y0 + 2), slice(x0, x1)), "bottom": (slice(y1 - 2, y1), slice(x0, x1))}

    def ramp_of(a):
        """1 everywhere except within `f` px of the spots where this frame's effect touches a cut edge (smoothstep, 0 at the spot)."""
        seed = np.zeros((h, w), bool)
        for s in sides:
            seed[lines[s]] |= a[lines[s]] > 128
        if not seed.any():
            return None
        d = ndimage.distance_transform_edt(~seed).astype(np.float32)
        t = np.clip(d / f, 0.0, 1.0)
        return t * t * (3.0 - 2.0 * t)
    # ONLY THE EFFECT fades, never the body (the user, 2026-11-28: "porque eu suavizaria a cabeça do monstro?", "o conceito de
    # suavizar só vale para efeitos especiais"): in every frame the creature is the biggest solid piece of the matte (alpha > 200: its head,
    # claws, wings, crest, the staff in its hand) plus the body of the clip's first and last frames; all of it keeps every pixel as drawn.
    # The protection is soft at its rim (a hard square-cornered one left a block of unfaded beam beside the Omnieye's roots, 2026-11-28).
    still = (alpha[0] > 128) | (alpha[-1] > 128)

    def protect(a):
        solid = a > 200
        lab, n = ndimage.label(solid)
        body = still.copy()
        if n:
            body |= lab == (int(np.argmax(ndimage.sum(solid, lab, range(1, n + 1)))) + 1)
        m = Image.fromarray(body.astype(np.uint8) * 255).filter(ImageFilter.MaxFilter(2 * grow + 1))
        return np.clip(np.asarray(m.filter(ImageFilter.GaussianBlur(grow)), np.float32) / 255.0 * 2.0, 0.0, 1.0)

    # NEVER anything solid, only the effect (the user, 2026-11-28: "bordas que escapam e mais nada", "NUNCA SÓLIDO, SÓ EFEITOS"): a pixel
    # the matte holds solid (alpha >= 230) is never touched, wherever it is; only the see-through effect at the escaping edge fades
    for fr, a in zip(frames, alpha):
        ramp = ramp_of(a)
        if ramp is not None:
            keep = np.maximum(ramp, protect(a))
            keep[a >= 230] = 1.0
            fr[..., 3] *= keep
    return sides


def resize_premultiplied(f, nw, nh):
    """A straight-alpha float RGBA frame resized to nw x nh: premultiplied (no dark or light fringe from the clear pixels),
    Lanczos per channel, ringing clamped (alpha 0..255, colour within its alpha), then straight again."""
    a = f[..., 3] / 255.0
    chans = [f[..., k] * a for k in range(3)] + [f[..., 3]]
    out = [np.asarray(Image.fromarray(ch.astype(np.float32), "F").resize((nw, nh), Image.LANCZOS)) for ch in chans]
    alpha = np.clip(out[3], 0, 255)
    an = alpha / 255.0
    rgb = [np.clip(out[k], 0, alpha) / np.maximum(an, 1e-4) for k in range(3)]
    rgb = [np.where(an > 1e-4, ch, 0) for ch in rgb]
    return np.dstack(rgb + [alpha]).astype(np.float32)


def zoom_at(keys, f):
    """The camera's zoom at video frame `f` from `cameraZoom` keys [[frame, zoom], ...], eased (smoothstep) between two keys."""
    if f <= keys[0][0]:
        return float(keys[0][1])
    for (f0, z0), (f1, z1) in zip(keys, keys[1:]):
        if f <= f1:
            t = (f - f0) / (f1 - f0)
            return float(z0 + (z1 - z0) * t * t * (3 - 2 * t))
    return float(keys[-1][1])


def camera_zoomed(frames, alpha, c):
    """`cameraZoom` (the user, 2026-11-25, the Witch's fall: "the witch during death increases in size because the camera pans in"):
    [[video frame, zoom], ...], the video camera's push-in measured on the figure (her standing height against her length lying
    still), eased between the keys. Every frame is shrunk by its zoom (premultiplied Lanczos, as `scaleTo`) about her lowest point,
    on the column of her standing feet, and that point set back toward the standing feet line by the share of the push done: she
    falls and lies at her standing size, on the ground she stood on. Frames before the first key are untouched."""
    from scipy import ndimage
    keys = c["cameraZoom"]
    k = c.get("standUntil", c["first"]) - c["first"] + 1
    feet = int(np.median([r for r in (sole_row(alpha[i]) for i in range(k)) if r is not None]))
    cols = np.nonzero((alpha[0][feet - 12:feet + 1] > 128).any(0))[0]
    ax = (cols.min() + cols.max()) / 2.0
    low = np.array([np.nonzero((f[..., 3] > 128).any(1))[0].max() for f in frames], np.float64)
    low = ndimage.uniform_filter1d(ndimage.median_filter(low, 5, mode="nearest"), 5, mode="nearest")
    zmax = max(z for _, z in keys)
    out = []
    for i, f in enumerate(frames):
        z = zoom_at(keys, c["first"] + i)
        if abs(z - 1.0) < 1e-4:
            out.append(f)
            continue
        h, w = f.shape[:2]
        nw, nh = max(1, round(w / z)), max(1, round(h / z))
        small = resize_premultiplied(f, nw, nh)
        sx, sy = nw / w, nh / h
        done = (z - 1.0) / (zmax - 1.0) if zmax > 1.0 else 1.0
        ox = int(round(ax - ax * sx))
        oy = int(round(low[i] + done * (feet - low[i]) - low[i] * sy))
        g = np.zeros_like(f)
        x0, y0 = max(0, ox), max(0, oy)
        x1, y1 = min(w, ox + nw), min(h, oy + nh)
        g[y0:y1, x0:x1] = small[y0 - oy:y1 - oy, x0 - ox:x1 - ox]
        out.append(g)
    print(f"{c['clip']}: camera zoom {keys}, about column {ax:.0f}, feet line {feet}")
    return out


def sole_row(a):
    solid = a > 230
    h = a.shape[0]
    for y in range(h - 1, 16, -1):
        col = solid[y - 15:y + 1].all(0)
        run = best = 0
        for v in col:
            run = run + 1 if v else 0
            best = max(best, run)
        if best >= 14:
            return y
    return None


def head_and_feet(a):
    m = a > 60
    ys, xs = np.nonzero(m)
    x0, x1 = xs.min(), xs.max()
    mid = (x0 + x1) // 2
    band = m[:, max(0, mid - a.shape[1] // 10): mid + a.shape[1] // 10]
    head = np.nonzero(band.any(1))[0].min()
    return int(head), int(ys.max())


def size_at_seams(c, spec):
    """`sizeAtSeams`, for EVERY set, Aldric and Garam included (the user, 2026-12-02: "can we apply that global ? might be the only
    time this is reasonable"; "it was just because i didnt want to change how they walk you can alter the rules for them to be frame
    zero compliant too"), unless a spec or clip says false: standing clips sized at their joins with the idle, walks on their upright
    frames, so the unit is one size through the whole set (only the size: how they walk is not touched). Out: a fall (`standUntil`, or
    a fall / death pose: its last frames lie on the floor) and a hovering creature (`floorRow`: no feet, its height is the video's)."""
    if c.get("sizeAtSeams", spec.get("sizeAtSeams")) is False:
        return False
    if "standUntil" in c or c.get("floorRow", spec.get("floorRow")) is not None:
        return False
    return not any(w in f"{c.get('clip', '')} {c.get('pose', '')}".lower() for w in ("fall", "death", "die"))


def hood_top(a, width=None, thick=None):
    """The figure's top: the first row holding a solid block `width` px wide and `thick` rows tall. The staff, its spikes
    and the orb's ring are thinner, so they do not count (in profile they rise above the hood); the hood is wider."""
    # sized to the video: 61 x 8 px in a 1280-tall frame (the cast's 720-tall video: 34 x 4)
    width = width or max(9, round(a.shape[0] * 61 / 1280))
    thick = thick or max(3, round(a.shape[0] * 8 / 1280))
    m = (a > 60).astype(np.int32)
    v = np.cumsum(np.pad(m, ((1, 0), (0, 0))), axis=0)
    m = np.zeros_like(m)
    m[:-(thick - 1)] = (v[thick:] - v[:-thick]) == thick  # solid `thick` rows down (the orb's ring is ~6 px)
    c = np.cumsum(np.pad(m, ((0, 0), (1, 0))), axis=1)
    wide = (c[:, width:] - c[:, :-width]) == width
    rows = np.nonzero(wide.any(1))[0]
    return int(rows.min())


def body_shift(prev, cur, rows, cols, rng=40):
    """Horizontal shift that lays `cur`'s body patch (alpha) on `prev`'s."""
    pa = prev[rows[0]:rows[1], cols[0]:cols[1]].astype(np.float32)
    best = (1e18, 0)
    for dx in range(-rng, rng + 1):
        c0, c1 = cols[0] + dx, cols[1] + dx
        if c0 < 0 or c1 > cur.shape[1]:
            continue
        e = np.abs(pa - cur[rows[0]:rows[1], c0:c1].astype(np.float32)).mean()
        if e < best[0]:
            best = (e, dx)
    return best[1]


def shifted(img, dx, dy):
    out = np.zeros_like(img)
    h, w = img.shape[:2]
    ys, yd = (slice(0, h - dy), slice(dy, h)) if dy >= 0 else (slice(-dy, h), slice(0, h + dy))
    xs, xd = (slice(0, w - dx), slice(dx, w)) if dx >= 0 else (slice(-dx, w), slice(0, w + dx))
    out[yd, xd] = img[ys, xs]
    return out


def best_loop(frames, lo, hi):
    """(start, end) inside the stretch whose seam (3 frames after the end against the start's 3) differs least."""
    small = [np.asarray(Image.fromarray(f.astype(np.uint8)).resize((f.shape[1] // 8, f.shape[0] // 8))).astype(np.float32)
             for f in frames]
    steps = np.median([np.abs(small[i] - small[i - 1]).mean() for i in range(1, len(small))])
    best = None
    for s in range(0, len(small)):
        for e in range(s + lo, min(len(small) - 2, s + hi + 1)):
            d = np.mean([np.abs(small[e + k] - small[s + k]).mean() for k in range(3)])
            if best is None or d < best[0]:
                best = (d, s, e)
    return best[1], best[2], best[0] / steps


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("spec")
    ap.add_argument("--only", default="")
    ap.add_argument("--relight-existing", default="", metavar="NEW_VERSION")
    a = ap.parse_args()
    spec_path = os.path.abspath(a.spec)
    spec = json.load(open(spec_path, encoding="utf-8"))
    if spec.get("preserveSourceColor"):
        # Explicit source-color policy: never reintroduce a discarded treatment.
        color_fields = ("colorMatch", "exposure", "flatHair", "flatRegions", "hairMatch")
        flags = ("flatLight", "postReduceLight", "postOutputLight")
        bad = [key for key in color_fields if key in spec]
        bad += [key for key in flags if spec.get(key)]
        if spec.get("light"):
            bad.append("light")
        for clip in spec["clips"]:
            bad += [f"{clip['clip']}.{key}" for key in color_fields if key in clip]
            bad += [f"{clip['clip']}.{key}" for key in flags if clip.get(key)]
            clip["flatLight"] = False  # the seamless walk procedure must not normalize its colors
        if bad or a.relight_existing:
            raise SystemExit("preserveSourceColor forbids color correction: " + ", ".join(bad or ["relight-existing"]))
    here = os.path.dirname(spec_path)
    only = set(filter(None, a.only.split(",")))
    result_path = os.path.join(here, spec.get("result", "cut-result.json"))  # a second set from the same frames writes its own
    try:  # the clips cut before; a result a power cut zero-filled (Slime64's, 2026-10-22) counts as none
        result = json.load(open(result_path, encoding="utf-8")) if os.path.exists(result_path) else {"clips": {}}
    except ValueError:
        result = {"clips": {}}

    # REGRA MÁXIMA (AGENTS.md, the user, 2026-11-25: "quero que salve esse padrão, nunca mais regredir"; 2026-11-27: "não é inteiro é o
    # maior loop possível"): every loop plays first..last, and first..last is the biggest loop possible (the longest stretch of good
    # frames that joins without a jump, measured by build/video-cut/seamless-loops.py), not the whole video. A loop range (loopMin /
    # loopMax) let the cut pick a short piece; any spec that still has one is refused here, before a single frame is written.
    short = [c["clip"] for c in spec["clips"] if (not only or c["clip"] in only) and ("loopMin" in c or "loopMax" in c)]
    if short:
        raise SystemExit(f"{os.path.basename(spec_path)}: loopMin / loopMax in {', '.join(short)}: proibido (REGRA MÁXIMA, AGENTS.md). "
                 "Todo laço é o maior laço possível (o maior trecho bom que emenda sem pulo, medido com build/video-cut/"
                 "seamless-loops.py) em first/last, não o vídeo inteiro: tire loopMin e loopMax do spec e corte de novo.")

    if a.relight_existing:
        result = relight_existing(spec, result, here, a.relight_existing, only)
        for path, data in ((result_path, result), (spec_path, spec)):
            with open(path + ".tmp", "w", encoding="utf-8") as f:
                json.dump(data, f, ensure_ascii=False, indent=1)
                f.write("\n")
            os.replace(path + ".tmp", path)
        return

    # Os laços seamless pelo procedimento do usuário (2026-11-29, docs/SPRITE_STANDARD.md "Laços seamless"): luz igualada com média
    # móvel circular de 5, nenhum quadro movido um a um (uma âncora por laço), 64 / 36 amostrados em círculo sem o quadro que fecha o
    # laço, a conferência da ETAPA 6 no resultado. Um conjunto por vez (o usuário, 2026-11-29: "não quero mais nenhum comando global é
    # sempre um por um cada caso é unico"): só no spec com `"seamlessProcedure": true`, posto quando aquela unidade é feita. NUNCA no
    # Aldric nem no Garam ("aldric é o unico que funciona dont mess with aldric or Garam"): aldric* / garam* cortam como antes.
    seamless_std = bool(spec.get("seamlessProcedure")) and not os.path.basename(here).startswith(("aldric", "garam"))
    ml_spec = importlib.util.spec_from_file_location("maior_loop", os.path.join(os.path.dirname(os.path.abspath(__file__)), "maior_loop.py"))
    maior_loop = importlib.util.module_from_spec(ml_spec)
    ml_spec.loader.exec_module(maior_loop)

    # A sheet clip with `normalMap` (the user, 2026-11-30, the Chain-Bound Penitent: "this one also has a normal map for us to try"):
    # true = the Hydra normal map beside the sheet ("<sheet>-normal-map.webp"), or a path. Its twin clip "<clip>~n" is cut from that
    # picture with the sheet's own alpha and none of the colour steps, so every crop, shift, pick and scale is the art's exactly; the
    # game lights the art with it (sprites.hlsl). Red = right, green = up, blue = toward the viewer; a mirrored frame turns red over.
    clips = []
    for c in spec["clips"]:
        clips.append(c)
        if c.get("normalMap") and "sheet" in c:
            nm = c["normalMap"] if isinstance(c["normalMap"], str) else os.path.splitext(c["sheet"])[0] + "-normal-map.webp"
            twin = {k: v for k, v in c.items() if k not in ("exposure", "colorMatch", "flatLight", "flatRegions", "normalMap")}
            clips.append(dict(twin, clip=c["clip"] + "~n", normalOf=nm))
    for c in clips:
        if only and c["clip"] not in only and c["clip"].split("~")[0] not in only:
            continue
        frame_ms = 1000.0 / FPS
        # só os andares: a parada é a cena inteira como está, nunca mexida por este procedimento (o usuário, 2026-11-29: "IDLE é uma
        # fucking cena inteira e ponto final", "idle não é um loop")
        seamless = seamless_std and c.get("mode") == "loop" and c.get("kind") == "walk" and "sheet" not in c
        if "sheet" in c:
            # a sprite sheet (the Cultist's hit and death, 2026-10-22): the user's own frames and timing, alpha as drawn
            frames, frame_ms = load_sheet(c["sheet"], c["first"], c["last"], c.get("normalOf"))
            if c.get("edgeFromFigure") and "normalOf" not in c:
                frames = [edge_from_figure(f) for f in frames]
            if c.get("andBack"):
                # `andBack` (the Embered Zombie's hit, 2026-11-12: "make a hit and fall from this fall video"): the frames
                # played forward, then back to the first, so the start of a fall becomes a recoil that returns to the stance
                frames = frames + frames[-2::-1]
            alpha = np.stack([np.clip(f[..., 3], 0, 255).astype(np.uint8) for f in frames])
        else:
            rgb, alpha = load_frames(os.path.join(ROOT, c["src"]), c["first"], c["last"])
            # `useFrame` {"video frame": video frame} (the user, 2026-11-25, the Witch's fall: her slapping hand is a pale smear in the
            # video's frame 152): a broken video frame shown as its neighbour, the video's own pixels, the clip's timing kept
            for bad, good in c.get("useFrame", {}).items():
                rgb[int(bad) - c["first"]] = rgb[int(good) - c["first"]]
                alpha[int(bad) - c["first"]] = alpha[int(good) - c["first"]]
            plate = backdrop_plate(rgb, alpha)
        if "sheet" in c:
            pass
        elif c.get("lightKey", {}).get("sourceScreen"):
            from source_screen_key import source_screen_key
            lo, hi = c["lightKey"].get("frames", [c["first"], c["last"]])
            plain = (lambda i: edge_key(rgb[i], alpha[i], plate)) if c.get("edgeKey", spec.get("edgeKey")) else (lambda i: unmix(rgb[i], alpha[i], plate))
            frames = [source_screen_key(rgb[i], alpha[i], c["lightKey"]["sourceScreen"], edge_key)
                      if lo <= c["first"] + i <= hi else plain(i) for i in range(len(rgb))]
        elif "lightKey" in c:
            # `lightKey` (the user, 2026-11-30, VesperaHolyStrike: "qual é a dificuldade em deixar a porra da luz, ela não tem nada a
            # ver com o fundo"; "precisa desenvolver um método correto e já botar no pipeline"): an effect made of LIGHT (rays, a
            # pillar, sparks, a glow) kept as light, on its `frames` [first, last]; the figure as the matte has it, over it
            lo, hi = c["lightKey"].get("frames", [c["first"], c["last"]])
            wall = light_wall(rgb, alpha)
            # `bodyFill` {"low", "high", "above"} (the user, 2026-11-30, the Full Wolf's claw: the trail crossing him took his chest and
            # paw out of the matte): inside the key's frames, what is darker than the wall above row `above` (his paws' line: the floor
            # shadow stays out) is figure too, from `low` to `high` darker; the light is then laid under it as before
            fill = c["lightKey"].get("bodyFill")
            bodyA = alpha
            if fill:
                rows = np.arange(alpha.shape[1])[:, None] < int(fill["above"])
                bodyA = alpha.copy()
                for i in range(len(rgb)):
                    if lo <= c["first"] + i <= hi:
                        d = wall.mean(-1) - np.asarray(rgb[i], np.float32).mean(-1)
                        k = np.clip((d - fill["low"]) / (fill["high"] - fill["low"]), 0, 1) * rows
                        bodyA[i] = np.maximum(alpha[i], np.round(k * 255)).astype(alpha.dtype)
                        # `close` px (the user, 2026-11-30: "all the middle frames are bad"): where the trail sweeps across him the
                        # matte cut a band out of his body; the body bridged over gaps up to that wide, only where the video shows light
                        # there, is solid with the video's own colour (the light over his fur, as filmed)
                        if fill.get("close"):
                            from scipy import ndimage
                            r = int(fill["close"])
                            disk = np.hypot(*np.mgrid[-r:r + 1, -r:r + 1]) <= r
                            solid = bodyA[i] > 128
                            bridged = ndimage.binary_closing(solid, structure=disk) & ~solid & rows
                            # not wall: any channel more than `notWall` off the wall (the light over his fur can be as bright as
                            # the wall but never its colour); the bare wall between his legs stays open
                            off = np.abs(np.asarray(rgb[i], np.float32) - wall).max(-1) > float(fill.get("notWall", 12))
                            bodyA[i][bridged & off] = 255
            body = (lambda i: edge_key(rgb[i], bodyA[i], plate)) if c.get("edgeKey", spec.get("edgeKey")) else (lambda i: unmix(rgb[i], bodyA[i], plate))
            frames = [light_key(rgb[i], body(i), wall, c["lightKey"]) if lo <= c["first"] + i <= hi else body(i) for i in range(len(rgb))]
            # `lightOver` (the user, 2026-11-30, choosing "his body from the filled cut with the glowing trail laid OVER him"): where the
            # fill closed the band the trail cut through him, his fur there is the nearest solid fur beside it and the trail's light is
            # screened on top of it (light = what the video shows brighter than that fur), so the trail shines in front of his chest
            if fill and fill.get("lightOver"):
                from scipy import ndimage
                knee, gain = float(c["lightKey"].get("knee", 0.08)), float(c["lightKey"].get("gain", 1.0))
                for i in range(len(rgb)):
                    if not lo <= c["first"] + i <= hi:
                        continue
                    band = (bodyA[i].astype(np.int32) > alpha[i].astype(np.int32) + 64) & (alpha[i] < 128)
                    solid = alpha[i] > 200
                    if not band.any() or not solid.any():
                        continue
                    _, (iy, ix) = ndimage.distance_transform_edt(~solid, return_indices=True)
                    f = frames[i]
                    fur = f[..., :3][iy, ix] / 255.0
                    v = np.asarray(rgb[i], np.float32) / 255.0
                    light = np.clip(1 - (1 - v) / np.maximum(1 - fur, 0.03), 0, 1)
                    light = np.clip((light - knee) / (1 - knee) * gain, 0, 1)
                    col = 1 - (1 - fur) * (1 - light)
                    f[..., :3][band] = col[band] * 255.0
                    f[..., 3][band] = 255.0
        elif "wallKey" in c:
            # a key's `frames` [first, last] (video numbering) limits it to those frames (the death: only while the staff falls)
            lo, hi = c["wallKey"].get("frames", [c["first"], c["last"]])
            # outside the key's frames the clip's own edge treatment (2026-12-02, Voss's final attack and cast: the frames before and after
            # the effect came out with the grey wall stuck to the robe's edges, as every clip without `edgeKey`)
            plain = (lambda i: edge_key(rgb[i], alpha[i], plate)) if c.get("edgeKey", spec.get("edgeKey")) else (lambda i: unmix(rgb[i], alpha[i], plate))
            if c["wallKey"].get("localOnly"):
                frames = [local_wall_key(rgb[i], alpha[i], plate, c["wallKey"], plain(i)) if lo <= c["first"] + i <= hi
                          else plain(i) for i in range(len(rgb))]
            else:
                frames = [unmix(rgb[i], *wall_key(rgb[i], alpha[i], plate, c["wallKey"])) if lo <= c["first"] + i <= hi
                          else plain(i) for i in range(len(rgb))]
        elif c.get("solidBody", spec.get("solidBody")):
            key = c.get("solidBody", spec.get("solidBody"))
            frames = [solid_body(rgb[i], alpha[i], plate, key if isinstance(key, dict) else {}) for i in range(len(rgb))]
        elif c.get("edgeKey", spec.get("edgeKey")):
            frames = [edge_key(rgb[i], alpha[i], plate) for i in range(len(rgb))]
        else:
            frames = [unmix(rgb[i], alpha[i], plate) for i in range(len(rgb))]
        defringe = c.get("edgeDefringe", spec.get("edgeDefringe"))
        if defringe and "sheet" not in c:
            dk = defringe if isinstance(defringe, dict) else {}
            # its `frames` [first, last] (video numbering) limits it to those frames, as the wallKey's
            dlo, dhi = dk.get("frames", [c["first"], c["last"]])
            frames = [edge_defringe(f, plate, dk) if dlo <= c["first"] + i <= dhi else f for i, f in enumerate(frames)]
        if "solidParts" in c and "sheet" not in c:
            frames = [solid_parts(f, c["solidParts"]) for f in frames]
        if "dropLoose" in c:
            # {"from": video frame, "gap": px}: from that frame on, the body only (drop_loose); before the boot rows and the clip's box
            dl = c["dropLoose"]
            k = dl["from"] - c["first"]
            frames = [drop_loose(f, dl.get("gap", 6)) if i >= k else f for i, f in enumerate(frames)]
        # every casting scene whose effect is cut straight by the picture's edge: the effect fades to nothing before that edge
        # (soften_edges; the user, 2026-11-28: "faz em todas as cenas de casting que chegam na borda ... para nunca sair do padrão")
        softened = soften_edges(frames, alpha) if "sheet" not in c and is_cast_clip(c) else []
        if "mirrorFrom" in c:
            # `mirrorFrom` (the user, 2026-10-28, the Giant Beetle's fall: "no final quando ele morre ele vira para o lado errado"):
            # the video's frames from this one on (video numbering) are turned left for right, before anything else, about the
            # middle column of that first frame's body (its opaque box), so the body stays where it lay and only its facing
            # changes: a creature the video turned round as it fell ends lying the way it stood. Composes with `mirror` (the
            # whole clip turned after the cut).
            k = c["mirrorFrom"] - c["first"]
            xs = np.nonzero((frames[k][..., 3] > 128).any(0))[0]
            axis2 = int(xs.min() + xs.max())  # twice the axis column: x -> axis2 - x
            w = frames[k].shape[1]
            src = axis2 - np.arange(w)
            ok = (src >= 0) & (src < w)

            def turned(f):
                g = np.zeros_like(f)
                g[:, ok] = f[:, src[ok]]
                return g

            frames = [turned(f) if i >= k else f for i, f in enumerate(frames)]
            if "normalOf" in c:  # a normal map's turned frames point the other way: red turned over
                for f in frames[k:]:
                    f[..., 0] = 255.0 - f[..., 0]
        if "exposure" in c:
            # `exposure` (stops; the user, 2026-10-24, Isolde's hit on a darker stone-wall set: "a shade lighter to match the
            # other light"): the figure's colour scaled in linear light, as more light on her, the alpha untouched
            g = 2.0 ** float(c["exposure"])
            for f in frames:
                x = f[..., :3] / 255.0
                x = np.where(x <= 0.04045, x / 12.92, ((x + 0.055) / 1.055) ** 2.4) * g
                f[..., :3] = np.where(x <= 0.0031308, x * 12.92, 1.055 * np.clip(x, 0, 1) ** (1 / 2.4) - 0.055).clip(0, 1) * 255
        if "colorMatch" in c:
            # `colorMatch` (the user, 2026-10-24, the same hit: "you can match it all if possible"): one curve per channel, in
            # linear light, measured by tools/scripts/sprites/match_light.py against the hero's reference clip (it starts at
            # black); past the curve's top a value keeps the top's ratio (the brightest glints are scaled, not flattened), the
            # alpha untouched
            for f in frames:
                x = f[..., :3] / 255.0
                x = np.where(x <= 0.04045, x / 12.92, ((x + 0.055) / 1.055) ** 2.4)
                for k, ch in enumerate("rgb"):
                    xin, xout = np.array(c["colorMatch"][ch], np.float64).T
                    v = x[..., k]
                    x[..., k] = np.where(v > xin[-1], v * (xout[-1] / xin[-1]), np.interp(v, xin, xout))
                f[..., :3] = np.where(x <= 0.0031308, x * 12.92, 1.055 * np.clip(x, 0, 1) ** (1 / 2.4) - 0.055).clip(0, 1) * 255
        if "cameraZoom" in c:
            frames = camera_zoomed(frames, alpha, c)
        n = len(frames)
        info = {"video": c.get("video", c.get("sheet")), "first": c["first"], "last": c["last"]}
        for field in ("sharedFrameZero", "frameZeroIn", "frameZeroOut", "frameZeroLead", "frameZeroTail"):
            if field in c:
                info[field] = c[field]
        if "exposure" in c:
            info["exposure"] = float(c["exposure"])
        if "colorMatch" in c:
            info["colorMatch"] = c["colorMatch"]["reference"]
        if "mirrorFrom" in c:
            info["mirrorFrom"] = c["mirrorFrom"]
        if softened:
            info["edgeSoften"] = softened
            print(f"{c['clip']}: the effect cut by the picture's {' / '.join(softened)} edge fades out before it (edgeSoften)")
        # Every video is framed its own way (the cast is landscape, ~660 px of figure; the staff counter ~4% closer than the
        # idle) and he steps in some (both strikes settle back in their first half second): each clip's frames are set on
        # its own feet line, and its median hood top to boot row is `figureUnits` tall, so he stands as tall on the same
        # ground in every clip with no resampling.
        if c["kind"] == "walk":
            al = [f[..., 3] for f in frames]
            h, w = al[0].shape
            # body patch: hood + chest, the rows between 8% and 40% of the figure, centred on frame 0's body
            hd, ft = head_and_feet(al[0].astype(np.uint8))
            rows = (hd + int((ft - hd) * 0.08), hd + int((ft - hd) * 0.40))
            ys, xs = np.nonzero(al[0][rows[0]:rows[1]] > 128)
            mid = int(np.median(xs))
            cols = (max(0, mid - 110), min(w, mid + 110))
            # the procedure's walks (`seamless`) follow the body's TEXTURE (grey x alpha), not its alpha: a big solid body (the horse's
            # barrel) is one flat blot in the alpha, every shift matches it and the old tracker ran 40 px a frame off (2026-11-29)
            trk = [f[..., :3].mean(-1) * (f[..., 3] > 128) for f in frames] if seamless else al
            x_off = [0]
            for i in range(1, n):
                x_off.append(x_off[-1] - body_shift(trk[i - 1], trk[i], rows, cols))
            if c.get("inPlace"):
                # `inPlace` (the Ashes Crawler, 2026-11-06): the video already walks in place; its wide flat shell fools the body
                # patch's tracking (the error adds up past the frame's width), so no frame is moved sideways
                x_off = [0] * n
            soles = [sole_row(x.astype(np.uint8)) for x in al]
            if c.get("floorRow", spec.get("floorRow")) is not None:
                # `floorRow` here too (the Nekomata's 360p walk, 2026-11-12): its thin legs hold no block solid enough for
                # sole_row, which read the belly as the feet; the video's floor row is the feet line and no frame is moved
                soles = [int(c.get("floorRow", spec.get("floorRow")))] * n
            target = int(np.median(soles))
            if seamless:
                # ETAPA 4: uma âncora por laço (a linha mediana), nenhum quadro levantado ou baixado um a um (o tremido); só o
                # deslocamento de lado de um andar que atravessa o vídeo (sem `inPlace`) continua como estava
                soles = [target] * n
            frames = [shifted(f, x_off[i], target - soles[i]) for i, f in enumerate(frames)]
            if "loopMin" in c:
                s, e, seam = best_loop(frames, c["loopMin"], c["loopMax"])
            else:  # a sheet drawn as a loop (Neera's WalkRight, 2026-10-22): the whole sheet is the loop
                s, e, seam = 0, len(frames), float("nan")
            frames = frames[s:e]
            tops = [hood_top(f[..., 3]) for f in frames]
            height = float(np.median([target - t for t in tops]))
            if size_at_seams(c, spec):
                # (the user, 2026-12-02: "her size must remain consistent during the whole animations set") a walk's head is lowest
                # when the legs are spread, so its median height is shorter than her standing pose and the walk came out bigger than
                # the idle; its upright frames (the legs passing, the 90th percentile of the heights) are her standing height
                height = float(np.percentile([target - t for t in tops], 90))
                info["sizeAtSeams"] = True
                print(f"{c['clip']}: size read on its upright frames (90th percentile): {height:.0f} px")
            info.update(loopFirst=int(c["first"] + s), loopLast=int(c["first"] + e - 1), seamSteps=round(float(seam), 2),
                        bootRow=int(target), bodyDrift=[int(min(x_off[s:e])), int(max(x_off[s:e]))])
            print(f"{c['clip']}: loop video frames {c['first'] + s}..{c['first'] + e - 1} ({e - s}), seam {seam:.2f} x a step, "
                  f"body moved {min(x_off)}..{max(x_off)} px, boot rows {min(soles)}..{max(soles)} -> {target}")
            sole = target
        else:
            # the boot row per frame, smoothed over 5 frames (a misread frame must not shake him), every frame moved onto
            # the clip's median line
            raw = [sole_row(alpha[i]) for i in range(n)]
            known = [r for r in raw if r is not None]
            raw = [r if r is not None else int(np.median(known)) for r in raw]
            boots = [int(np.median(raw[max(0, i - 2):i + 3])) for i in range(n)]
            tops = [hood_top(alpha[i]) for i in range(n)]
            floor = c.get("floorRow", spec.get("floorRow"))
            if floor is not None:
                # `floorRow` (the Radiant Familiar, 2026-11-12): a creature that hovers has no feet on the ground to read, so
                # the video's floor row is the feet line of every clip and no frame is moved (one locked camera): it floats
                # over its hex in the idle and lands on it in the fall
                sole = int(floor)
                height = float(np.median([sole - tops[i] for i in range(n)]))
                boots = [sole] * n
            elif "standUntil" in c:
                # a fall (death): he leaves his feet, so the feet line and the height come only from the frames up to video
                # frame `standUntil`, where he still stands, and no frame is moved (the camera is locked)
                k = c["standUntil"] - c["first"] + 1
                sole = int(np.median(boots[:k]))
                height = float(np.median([boots[i] - tops[i] for i in range(k)]))
                boots = [sole] * n
            else:
                sole = int(np.median(boots))
                height = float(np.median([boots[i] - tops[i] for i in range(n)]))
            if seamless:
                boots = [sole] * n  # ETAPA 4: uma âncora por laço, nenhum quadro movido um a um
            frames = [shifted(f, 0, sole - boots[i]) if boots[i] != sole else f for i, f in enumerate(frames)]
            info["bootRow"], info["bootRows"] = sole, [int(min(boots)), int(max(boots))]
            print(f"{c['clip']}: boot rows {min(boots)}..{max(boots)} -> {sole}")
            if "loopMin" in c:
                # a stand loop: a hard cut at the stretch's best seam, every frame the video's own (no blend)
                s, e, seam = best_loop(frames, c["loopMin"], c["loopMax"])
                frames = frames[s:e]
                height = float(np.median([boots[i] - tops[i] for i in range(s, e)]))
                info.update(loopFirst=int(c["first"] + s), loopLast=int(c["first"] + e - 1), seamSteps=round(float(seam), 2))
                print(f"{c['clip']}: loop video frames {c['first'] + s}..{c['first'] + e - 1} ({e - s}), seam {seam:.2f} x a step")
            if size_at_seams(c, spec):
                # `sizeAtSeams` (the user, 2026-12-02, Isolde V3: "they all match just make the seams on the same size"): the height
                # read only where the clip joins the idle, its first and last 5 frames (the reference pose), not the median of the
                # whole clip, so her pose at every join is exactly `figureUnits` tall in every clip (an effect or a lean in the middle
                # can never pull the size); the idle measured the same way, at its frame 0 end
                k, o = min(5, len(frames)), (s if "loopMin" in c else 0)  # boots / tops count from the clip's own first frame
                ends = [o + i for i in list(range(k)) + list(range(len(frames) - k, len(frames)))]
                if c.get("mode") == "pingpong":  # a waiting loop never comes back to its frame 0: only its start is the join
                    ends = ends[:k]
                height = float(np.median([boots[i] - tops[i] for i in ends]))
                info["sizeAtSeams"] = True
                print(f"{c['clip']}: size read at its seams (first and last {k} frames): {height:.0f} px")
            xf = c.get("crossfade", 0)
            if xf:
                # a loop's seam: its last `xf` frames blend into the video frames just before its first (premultiplied),
                # so the last frame leads into the first as the video itself does
                pre_rgb, pre_a = load_frames(os.path.join(ROOT, c["src"]), c["first"] - xf, c["first"] - 1)
                pre = [unmix(pre_rgb[i], pre_a[i], plate) for i in range(xf)]
                for k in range(xf):
                    t = (k + 1) / (xf + 1)
                    f, g = frames[n - xf + k], pre[k]
                    pa = f[..., 3:] / 255 * (1 - t) + g[..., 3:] / 255 * t
                    pc = f[..., :3] * f[..., 3:] / 255 * (1 - t) + g[..., :3] * g[..., 3:] / 255 * t
                    frames[n - xf + k] = np.dstack([pc / np.maximum(pa, 1e-4), pa * 255]).astype(np.float32)
                info["crossfade"] = xf
        if c.get("pingPongFromLast"):
            # (the user, 2026-10-27, the Swamp Blue Deer's hit: the projectile's frames left out, "ping pong like starting from the
            # last frame"): the clip played from its last frame back to its first and on to its last again, every frame the
            # video's own; it starts and ends on the last frame
            frames = frames[::-1] + frames[1:]
            info["pingPongFromLast"] = True
        if c.get("thereAndBack"):
            # `thereAndBack` (the Radiant Familiar's hit, 2026-11-12): the clip played from its first frame to its last and back to
            # its first, every frame the video's own; it starts and ends on the idle pose it was cut beside
            frames = frames + frames[-2::-1]
            info["thereAndBack"] = True
        if "zeroFrame" in c:
            # `zeroFrame` (the user, 2026-11-26, Neera's idle: "o loop inteiro se iniciando sempre do ponto parado inicial, depois ping
            # pong"; the zero point is where she stands in her reference pose): the whole stretch back and forth as one loop that
            # starts on that video frame: zero -> last -> first -> zero, every frame the video's own; the game plays it as a `loop`
            # and starts it (and starts it again after any action) on its frame 0, the zero point
            r = c["zeroFrame"] - c["first"]
            cycle = frames + frames[-2:0:-1]
            frames = cycle[r:] + cycle[:r]
            info["zeroFrame"] = c["zeroFrame"]
        if seamless and c.get("flatLight") is not False and not isinstance(c.get("flatLight"), dict):
            # ETAPA 3: todo laço com a luz igualada à média do laço inteiro, cada quadro (sem suavizar: no cavalo, 2026-11-29, a média
            # móvel de 5 deixou 6% de brilho a mais na volta, 3,3x o maior passo entre vizinhos: o pisco que a etapa quer tirar)
            c = dict(c, flatLight=True)
        if c.get("flatLight"):
            # `flatLight` (the user, 2026-11-28, Voss's walk up: "a luz muda um pouco ao longo do loop ... a diferença de luz aparece
            # como um 'pisco' a cada repetição"): every frame of the loop brought to the loop's own mean light. Per frame, the mean of
            # each channel (linear light) over the opaque pixels only; multiplier = the loop's mean / the frame's, per channel, applied
            # to the frame's colour; pose, place, size, alpha and frame count untouched. Done on the whole loop before a copy picks its
            # frames, so Alta, Média, Leve and Cinemática get the same correction. {"smooth": 5} = the multipliers averaged over that
            # many frames, circular (only if the seam still flickers after the plain correction).
            def lin(v):
                v = v / 255.0
                return np.where(v <= 0.04045, v / 12.92, ((v + 0.055) / 1.055) ** 2.4)

            means = np.array([lin(f[..., :3][f[..., 3] >= 250].astype(np.float64)).mean(0) for f in frames])
            mult = means.mean(0) / means
            sm = int(c["flatLight"].get("smooth", 0)) if isinstance(c["flatLight"], dict) else 0
            if sm > 1:
                h = sm // 2
                mult = np.array([mult[[(i + k) % len(mult) for k in range(-h, h + 1)]].mean(0) for i in range(len(mult))])
            luma = np.array([0.2126, 0.7152, 0.0722])
            before = means @ luma
            for f, g in zip(frames, mult):
                x = lin(f[..., :3].astype(np.float64)) * g
                f[..., :3] = np.where(x <= 0.0031308, x * 12.92, 1.055 * np.clip(x, 0, 1) ** (1 / 2.4) - 0.055).clip(0, 1) * 255
            after = np.array([lin(f[..., :3][f[..., 3] >= 250].astype(np.float64)).mean(0) for f in frames]) @ luma
            info["flatLight"] = {"before": [round(float(before.min()), 5), round(float(before.max()), 5)],
                                 "after": [round(float(after.min()), 5), round(float(after.max()), 5)],
                                 "seamAfter": round(float(abs(after[-1] - after[0])), 6),
                                 "neighbourMaxAfter": round(float(np.abs(np.diff(after)).max()), 6)}
            print(f"{c['clip']}: flatLight {info['flatLight']}")
        # `flatHair` (the user, 2026-12-02, Isolde's walks: "make sure you fix light changes on her hair"; measured: her hair's light
        # swung 8-17% through the walk while her costume moved 2-4%): only the hair's light is levelled, frame by frame, to its mean
        # over the whole clip, per channel in linear light. The hair = the figure's red-brown pixels (red over blue by 40+, red 70+,
        # not near white), its mask softened 2 px so no edge shows; nothing else of the frame is touched.
        if c.get("flatHair") and len(frames) > 1:
            from scipy import ndimage

            def lin_h(v):
                v = v / 255.0
                return np.where(v <= 0.04045, v / 12.92, ((v + 0.055) / 1.055) ** 2.4)

            def hair_mask(f):
                r, g_, b, al = f[..., 0], f[..., 1], f[..., 2], f[..., 3]
                m = ((r - b) > 40) & (r > 70) & ((r + g_ + b) / 3 < 170) & (al > 128)
                return ndimage.gaussian_filter(m.astype(np.float32), 2.0)

            masks = [hair_mask(f) for f in frames]
            means = [lin_h(f[..., :3][mk > 0.5].astype(np.float64)).mean(0) if (mk > 0.5).sum() > 50 else None
                     for f, mk in zip(frames, masks)]
            ok = [m for m in means if m is not None]
            if ok:
                target = np.mean(ok, axis=0)
                for f, mk, mn in zip(frames, masks, means):
                    if mn is None:
                        continue
                    x = lin_h(f[..., :3].astype(np.float64))
                    y = x * (1 + (target / np.maximum(mn, 1e-6) - 1) * mk[..., None])
                    f[..., :3] = np.where(y <= 0.0031308, y * 12.92, 1.055 * np.clip(y, 0, 1) ** (1 / 2.4) - 0.055).clip(0, 1) * 255
                luma = np.array([0.2126, 0.7152, 0.0722])
                before = np.array(ok) @ luma
                info["flatHair"] = {"before": [round(float(before.min()), 5), round(float(before.max()), 5)], "after": round(float(target @ luma), 5)}
                print(f"{c['clip']}: flatHair {info['flatHair']}")
        # `hairMatch` (the user, 2026-12-02, Isolde's new walks: "o cabelo está muito diferente", then "Yes, add it" to the preview): only
        # her hair's colours mapped onto the hair of a reference (her idle's matte: {"reference": <src dir>, "frames": "a:b"}), channel by
        # channel in linear light, quantile to quantile (as match_light.py, but on the hair alone: matching the whole figure left the hair
        # as it was and reddened a face). The hair = red-brown pixels of the figure (red over blue by 30+, red 60+ and 15% over green,
        # not near white), the mask softened 2 px; nothing else of the frame is touched.
        if c.get("hairMatch") and len(frames) > 0:
            from scipy import ndimage

            def lin_m(v):
                v = v / 255.0
                return np.where(v <= 0.04045, v / 12.92, ((v + 0.055) / 1.055) ** 2.4)

            def hm(rgb, al):
                r, g_, b = rgb[..., 0], rgb[..., 1], rgb[..., 2]
                return ((r - b) > 30) & (r > 60) & (rgb.mean(-1) < 190) & (r > g_ * 1.15) & (al > 128)

            hq = [1, 3, 5, 10, 15, 20, 25, 30, 40, 50, 60, 70, 75, 80, 85, 90, 95, 97, 99]
            hr = c["hairMatch"]
            ra, rb = (int(v) for v in hr["frames"].split(":"))
            ref_px = []
            for i in range(ra, rb + 1, max(1, (rb - ra) // 10)):
                s_ = np.asarray(Image.open(os.path.join(ROOT, hr["reference"], f"src-{i:04d}.png")).convert("RGB")).astype(np.float64)
                a_ = np.asarray(Image.open(os.path.join(ROOT, hr["reference"], f"alpha-{i:04d}.png")).convert("L"))
                ref_px.append(s_[hm(s_, a_)])
            ref_px = lin_m(np.concatenate(ref_px))
            src_px = lin_m(np.concatenate([f[..., :3][hm(f[..., :3], f[..., 3])].astype(np.float64)
                                           for f in frames[::max(1, len(frames) // 12)]]))
            curves = [(np.percentile(src_px[:, k], hq), np.percentile(ref_px[:, k], hq)) for k in range(3)]
            for f in frames:
                soft = ndimage.gaussian_filter(hm(f[..., :3], f[..., 3]).astype(np.float32), 2.0)[..., None]
                x = lin_m(f[..., :3].astype(np.float64))
                y = np.stack([np.interp(x[..., k], *curves[k]) for k in range(3)], -1)
                z = x * (1 - soft) + y * soft
                f[..., :3] = np.where(z <= 0.0031308, z * 12.92, 1.055 * np.clip(z, 0, 1) ** (1 / 2.4) - 0.055).clip(0, 1) * 255
            info["hairMatch"] = {"reference": hr["reference"], "frames": hr["frames"]}
            print(f"{c['clip']}: hairMatch to {hr['reference']} {hr['frames']}")
        if c.get("flatRegions"):
            info["flatRegions"] = flat_regions(frames, c["flatRegions"])
            print(f"{c['clip']}: flatRegions {info['flatRegions']}")
        # NO REPEATED FRAME IN A LOOP (the user, 2026-12-01: "lets try to avoid reapting frame when building the loops"): a loop's last
        # frame that is a copy of its first (a video made to loop, "first and last frame matched") would show that picture twice at
        # every seam; it is left out. A copy = the seam's change under half the clip's median change between neighbours (premultiplied
        # colour, a quarter size). Pingpong / zeroFrame / there-and-back clips are built to turn on their ends and are not touched.
        is_loop = c.get("mode") == "loop" and not any(k in c for k in ("zeroFrame", "pingPongFromLast", "thereAndBack"))
        shared_zero_out = bool(c.get("sharedFrameZero") or c.get("frameZeroOut"))
        keep_loop_frames = bool(c.get("keepLoopFrames"))
        if keep_loop_frames:
            info["keepLoopFrames"] = True
        if is_loop and not keep_loop_frames and not shared_zero_out and len(frames) > 3:
            def small(f):
                g = f[::4, ::4].astype(np.float32)
                return g[..., :3] * (g[..., 3:] / 255.0)
            neigh = [float(np.abs(small(frames[k + 1]) - small(frames[k])).mean()) for k in range(len(frames) - 1)]
            seam = float(np.abs(small(frames[-1]) - small(frames[0])).mean())
            med = float(np.median(neigh))
            if med > 0 and seam < 0.5 * med:
                frames = frames[:-1]
                info["repeatDropped"] = {"seam": round(seam, 3), "neighbourMedian": round(med, 3)}
                print(f"{c['clip']}: the last frame repeats the first (seam {seam:.2f} < half the neighbours' {med:.2f}): left out")
        # NO REPEATED FRAME WHEN AN ACTION GOES BACK TO THE IDLE (the user, 2026-12-01: "the actions, when they return to idle position
        # might leave a dupe frame"): the game restarts the idle at its frame 0 after an action (idleFromZero); an action played once
        # whose last frame is a copy of the idle's frame 0 (a frame zero video coming back to its stance) would show that picture
        # twice at the switch, so it is left out. Read on the mattes, both from the video frames as filmed (premultiplied grey, a
        # quarter size): the change from the action's last frame to the idle's frame 0 under half the action's median change
        # between neighbours. Only when both come from videos (a sheet has no matte) and the clip is not the idle itself.
        idle_spec = next((x for x in spec["clips"] if x.get("pose") == "idle"), None)
        if (c.get("mode") == "once" and not shared_zero_out and idle_spec is not None and idle_spec is not c and "src" in c and "src" in idle_spec
                and "sheet" not in c and len(frames) > 3):
            def raw(src, i):
                g = np.asarray(Image.open(os.path.join(ROOT, src, f"src-{i:04d}.png")).convert("L"))[::4, ::4].astype(np.float32)
                a = np.asarray(Image.open(os.path.join(ROOT, src, f"alpha-{i:04d}.png")).convert("L"))[::4, ::4].astype(np.float32)
                return g * a / 255.0
            zero_i = idle_spec.get("zeroFrame", idle_spec["first"])
            try:
                zero = raw(idle_spec["src"], zero_i)
                last_i = c["first"] + len(frames) - 1
                tail = [raw(c["src"], k) for k in range(max(c["first"], last_i - 24), last_i + 1)]
                if zero.shape == tail[-1].shape:
                    med = float(np.median([np.abs(tail[k + 1] - tail[k]).mean() for k in range(len(tail) - 1)]))
                    gap = float(np.abs(tail[-1] - zero).mean())
                    if med > 0 and gap < 0.5 * med:
                        frames = frames[:-1]
                        info["idleZeroDropped"] = {"gap": round(gap, 3), "neighbourMedian": round(med, 3)}
                        print(f"{c['clip']}: its last frame repeats the idle's frame 0 (gap {gap:.2f} < half the neighbours' {med:.2f}): left out")
            except FileNotFoundError:
                pass
        # `frameCount` (a clip's or the spec's; the user, 2026-10-22, "Slime36 with 36 frames per animation"): that many of the
        # clip's frames, picked evenly from its first to its last, each kept as it is (no blend); the clip keeps its duration. A loop
        # is picked round its circle with the end left out (its first frame is what follows its last), so a copy never shows the
        # seam's picture twice (2026-12-01)
        n_full = len(frames)
        # the union box is taken over every frame of the clip, before a copy picks some of them (the user, 2026-11-25: "voss is
        # definitely stretched during casting"): the game draws every copy (Média, Leve) in the Alta pose's box, so a copy cut to the
        # union of only its picked frames (the cast's widest flash frames left out) came out narrower and was drawn pulled wide
        m = np.zeros(frames[0].shape[:2], bool)
        for f in frames:
            m |= f[..., 3] > 0
        want_n = c.get("frameCount", spec.get("frameCount"))
        if want_n and want_n < n_full:
            if seamless or is_loop:
                # ETAPA 5: o laço amostrado em círculo, o fim exclusivo (o quadro que fecharia o laço é o próprio quadro 0): cada
                # troca anda o mesmo tanto, a volta também; a duração não muda. Menor que 64 / 36: fica como está, nunca esticado.
                # Todo laço, não só o dos andares (2026-12-01: nenhum quadro repetido na volta)
                pick = [k * n_full // want_n for k in range(want_n)]
            else:
                pick = [round(k * (n_full - 1) / (want_n - 1)) for k in range(want_n)]
            frames = [frames[k] for k in pick]
            frame_ms = frame_ms * n_full / want_n
            info["frameCountFrom"] = n_full
        # `frameStepNear` (the spec's; the user, 2026-10-27, Voss's Leve "com passo inteiro, como os besteiros"): every Nth frame
        # of the clip, N the whole number that leaves about that many, each held N frames' time: one fixed time a frame and one
        # even step of motion (the game maps the full clip's frame f to f / N, MapStage lightStepOf)
        near = spec.get("frameStepNear")
        if near and not want_n:
            step = max(1, round(n_full / near))
            frames = frames[::step]
            frame_ms = frame_ms * step
            info.update(frameStep=step, frameStepFrom=n_full)
        # `figurePx` (a clip's or the spec's): one fixed figure height in pixels instead of the clip's measured one, for a creature
        # whose shape changes (the Corrosive Slime flattens to walk and to strike, 2026-10-22) filmed with one camera in every video:
        # every clip then keeps the same pixel scale, so it is drawn the same size in every pose
        if "figurePx" in c or "figurePx" in spec:
            height = float(c.get("figurePx", spec.get("figurePx")))
        clip_units_px = spec["figureUnits"] / height
        info["figurePx"] = round(height, 1)
        print(f"{c['clip']}: figure {height:.0f} px -> {clip_units_px:.6f} units a pixel")
        # cut every frame to the clip's union box (+ margin, `m` above: all its frames), the feet line kept
        ys, xs = np.nonzero(m)
        pad = 4
        x0, x1 = max(0, xs.min() - pad), min(m.shape[1], xs.max() + 1 + pad)
        y0, y1 = max(0, ys.min() - pad), min(m.shape[0], max(ys.max() + 1, sole + 1) + pad)
        if "bodyAt" in c:
            # the card stands centred on its hex: the hood's centre must sit `bodyAt` units from the frame's centre as in
            # the clip's other poses, or he slides sideways when the pose starts (cast v02's glow widened its frame on the
            # left only); the frame is widened with clear columns on the side that needs them
            t = hood_top(frames[0][..., 3])
            hx = np.nonzero((frames[0][t + 20:t + 120, :, 3] > 128).any(0))[0]
            hood = (hx.min() + hx.max()) / 2
            want = c["bodyAt"] / clip_units_px  # px from the frame's centre
            shift = int(round(2 * (hood - want) - (x0 + x1)))  # x0 + x1 must become 2 * (hood - want)
            # past the video's own edge when it must (the slime's hit and death fill the whole width): clear columns there
            if shift > 0:
                x1 = x1 + shift
            elif shift < 0:
                x0 = x0 + shift
            info["bodyAt"] = round(((hood - (x0 + x1) / 2)) * clip_units_px, 4)
        out_dir = os.path.join(here, f"{c['clip']}-{c.get('version', spec['version'])}")  # a clip's own version wins
        os.makedirs(out_dir, exist_ok=True)
        for old in os.listdir(out_dir):
            if old.endswith(".png"):
                os.remove(os.path.join(out_dir, old))
        # `scaleTo` (the user, 2026-10-21: "deixar todos em ~610 px"): the clip's figure brought down to that many pixels
        # tall, so every clip of the hero is drawn at one size on the GPU (the videos were framed ~1100 vs ~610 px); the only
        # resampling in the pipeline, done once on the cut frames: premultiplied alpha, Lanczos, every frame kept
        scale = min(1.0, c["scaleTo"] / height) if "scaleTo" in c else 1.0
        if "scaleBy" in c:  # a share of the video's own size (a creature with no ~1100 px figure: the slime's Média = 0.555, Voss's ratio)
            scale = min(1.0, float(c["scaleBy"]))
        w0, h0 = int(x1 - x0), int(y1 - y0)
        nw, nh = (max(1, round(w0 * scale)), max(1, round(h0 * scale))) if scale < 1.0 else (w0, h0)
        units_out = clip_units_px * w0 / nw if scale < 1.0 else clip_units_px
        sole_out = (sole - y0 + 0.5) * nh / h0 - 0.5
        bb = np.zeros((nh, nw), bool)
        drawn = []  # the frames as the game draws them, for the ETAPA 6 check of a loop
        post_output = bool(c.get("postReduceLight")) and scale < 1.0
        post_frames = []
        for i, f in enumerate(frames):
            if x0 >= 0 and x1 <= f.shape[1]:
                cut = f[y0:y1, x0:x1]
            else:  # widened past the video's edge (bodyAt): clear columns beyond it
                cut = np.zeros((y1 - y0, x1 - x0, 4), np.float32)
                sx0, sx1 = max(0, x0), min(f.shape[1], x1)
                cut[:, sx0 - x0:sx1 - x0] = f[y0:y1, sx0:sx1]
            if scale < 1.0:
                cut = resize_premultiplied(cut, nw, nh)
            px = np.clip(cut + 0.5, 0, 255).astype(np.uint8)
            dsp = c.get("despeck", spec.get("despeck"))
            if dsp:  # its sizes are in the video's own pixels: a scaled copy scales them
                px = despeck(px, dsp["maxArea"] * scale * scale, dsp["minGap"] * scale)
            if c.get("mirror"):  # the clip faces the other way in its video (the slime's strike): turned to face as the others
                px = np.ascontiguousarray(px[:, ::-1])
                if "normalOf" in c:  # the normal map's right is now left: red turned over
                    px[..., 0] = 255 - px[..., 0]
            bb |= px[..., 3] > 60
            if post_output:
                post_frames.append(px)
            else:
                if seamless:
                    drawn.append(px[::2, ::2].copy())  # half size: the check's own reduction is coarser; the memory stays small
                Image.fromarray(px, "RGBA").save(os.path.join(out_dir, f"{c['clip']}-{i + 1}.png"), optimize=False, compress_level=6)
        if post_output:
            post_frames, info["postReduceLight"] = post_reduce_light(post_frames)
            for i, px in enumerate(post_frames):
                if seamless:
                    drawn.append(px[::2, ::2].copy())
                Image.fromarray(px, "RGBA").save(os.path.join(out_dir, f"{c['clip']}-{i + 1}.png"), optimize=False, compress_level=6)
            del post_frames
        nat = [nw, nh]
        bys, bxs = np.nonzero(bb)
        if scale < 1.0:
            info["scaledTo"] = round(height * nh / h0, 1)
            if "bodyAt" in info:
                info["bodyAt"] = round(info["bodyAt"], 4)  # units: unchanged by the scale
        info.update(frames=len(frames), frameMs=frame_ms, nat=nat,
                    crop=[int(bxs.min()), int(bys.min()), int(bxs.max() - bxs.min() + 1), int(bys.max() - bys.min() + 1)],
                    box={"w": round(nat[0] * units_out, 5), "h": round(nat[1] * units_out, 5),
                         "foot": round(float(nh - 1 - sole_out) * units_out, 5)},
                    pattern=os.path.relpath(os.path.join(out_dir, f"{c['clip']}-{{}}.png"), ROOT).replace("\\", "/"))
        if drawn:
            # ETAPA 6, numérica (maior_loop.loop_check): se falhar, nada é remendado; fica escrito qual conferência falhou
            info["loopCheck"] = maior_loop.loop_check(drawn)
            q = info["loopCheck"]
            print(f"{c['clip']}: ETAPA 6 {'ok' if q['ok'] else 'FALHOU: ' + ', '.join(q['failed'])} (emenda {q.get('seam')}, "
                  f"luz {q.get('light')}, posição {q.get('position')})")
            del drawn
        if "impactFrame" in c:
            info["impact"] = round((c["impactFrame"] - c["first"]) / n_full, 4)
        if "releaseFrame" in c:  # a bow pose: the share at which the arrow leaves the bow (the game's arrow flies from there)
            info["release"] = round((c["releaseFrame"] - c["first"]) / n_full, 4)
        result["clips"][c["clip"]] = info
        print(f"{c['clip']}: {len(frames)} frames {nat[0]} x {nat[1]}, box {info['box']}")
    # the result file read again just before writing, and only this run's clips replaced in it (2026-12-01: two cuts of the same set ran
    # together, Voss's emote 2 and his walks; the one that ended last wrote its old copy of the file over the other's walk right, so the
    # game kept the old walk's Média / Leve / Cinemática beside the new Alta)
    done = {k: v for k, v in result["clips"].items() if not only or k in only}
    try:
        result = json.load(open(result_path, encoding="utf-8")) if os.path.exists(result_path) else {"clips": {}}
    except ValueError:
        pass
    result.setdefault("clips", {}).update(done)
    text = json.dumps(result, indent=1) + "\n"  # whole before the file is touched
    with open(result_path + ".tmp", "w", encoding="utf-8") as f:
        f.write(text)
    os.replace(result_path + ".tmp", result_path)

    # The Cinemática copy (the user, 2026-11-21: "this chain should be applied to the new cuts im doing as they go"): after a set's Alta
    # cut (its cut.json, with Média / Leve copies beside it), the same clips again at every frame and ~610 px, from the same mattes
    # (quality_copies.py --tags cine-media writes the spec from cut.json as it is now; the Lanczos step above is the only resampling).
    if os.path.basename(spec_path) == "cut.json" and os.path.exists(os.path.join(here, "cut-64-media.json")):
        import subprocess
        import sys
        tools = os.path.dirname(os.path.abspath(__file__))
        subprocess.run([sys.executable, "-I", os.path.join(tools, "quality_copies.py"), spec_path, "cine", "--tags", "cine-media"], check=True)
        subprocess.run([sys.executable, "-I", os.path.abspath(__file__), os.path.join(here, "cut-cine-media.json")] + (["--only", a.only] if a.only else []),
                       check=True)


if __name__ == "__main__":
    main()
