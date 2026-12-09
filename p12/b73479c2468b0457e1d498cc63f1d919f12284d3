"""The falling leaves' textures, out of ONE real leaf (the user's two pictures, 2026-12-08: "folhas em attachments").

    python -I tools/scripts/fx/make_leaf_textures.py

In:  Attachments/Folhas/Folha1magenta.jpg       the green leaf from above on magenta (#FF00FF), stem down
     Attachments/Folhas/TransulicedzFolha01.jpg the same leaf lit from behind, on white
     (copied once to content/fx/leaves/source/leaf_color.jpg and leaf_backlit.jpg: the originals are kept, and the script reads
     those copies afterwards, so it can be run again)
Out: content/fx/leaves/leaf_albedo.png  512 x 512, RGB = colour (the magenta taken out of the edge), A = the leaf's cover
     content/fx/leaves/leaf_normal.png  RGB = the normal (the veins in low relief, Sobel of the colour's luminance)
     content/fx/leaves/leaf_trans.png   R = how much light crosses the leaf (the backlit picture, grey, 0..1; veins dark)
     content/fx/leaves/leaf.json        where the leaf lies in the square (u0, u1, v0, v1), its width / height, the midrib's u
     content/fx/leaves/preview.png      the three, and the leaf over grey / black / white to check its edge

The steps: chroma key (distance to the backdrop's own colour in the picture, a soft 2-3 px edge), despill (the magenta's share
taken out of the edge texels), crop to the leaf + 4 px, kept in proportion and centred in 512 x 512; the backlit leaf's own
outline laid over the colour leaf's (their boxes matched); the smaller sizes (mips) are made when the game loads the images
(engine/render/Renderer.cpp), keeping the leaf's cover in each.
"""
import json
import os
import shutil

import numpy as np
from PIL import Image
from scipy import ndimage

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
IN_COLOR = os.path.join(ROOT, "Attachments", "Folhas", "Folha1magenta.jpg")
IN_BACK = os.path.join(ROOT, "Attachments", "Folhas", "TransulicedzFolha01.jpg")
OUT = os.path.join(ROOT, "content", "fx", "leaves")
SRC = os.path.join(OUT, "source")
SIZE, MARGIN = 512, 4


def keep(original, name):
    """The original, kept beside the outputs the first time; afterwards the kept copy is what is read."""
    os.makedirs(SRC, exist_ok=True)
    kept = os.path.join(SRC, name)
    if not os.path.exists(kept):
        shutil.copyfile(original, kept)
    return kept


def key_out(rgb, backdrop, lo, hi):
    """Alpha from the distance to the backdrop's colour: 0 within lo of it, 1 beyond hi."""
    dist = np.sqrt(((rgb - backdrop) ** 2).sum(axis=2))
    return np.clip((dist - lo) / (hi - lo), 0.0, 1.0)


def biggest(mask):
    """Only the biggest connected piece (the leaf), holes filled."""
    labels, n = ndimage.label(mask)
    if n == 0:
        raise SystemExit("no leaf found")
    sizes = ndimage.sum(mask, labels, range(1, n + 1))
    return ndimage.binary_fill_holes(labels == (1 + int(np.argmax(sizes))))


def box(mask):
    ys, xs = np.nonzero(mask)
    return xs.min(), ys.min(), xs.max() + 1, ys.max() + 1


def main():
    color = np.asarray(Image.open(keep(IN_COLOR, "leaf_color.jpg")).convert("RGB"), dtype=np.float64) / 255.0
    back = np.asarray(Image.open(keep(IN_BACK, "leaf_backlit.jpg")).convert("RGB"), dtype=np.float64) / 255.0

    # 1. Chroma key. The backdrop's own colour is read off the picture's border (a JPEG's magenta is not exactly #FF00FF).
    border = np.concatenate([color[:24].reshape(-1, 3), color[-24:].reshape(-1, 3), color[:, :24].reshape(-1, 3), color[:, -24:].reshape(-1, 3)])
    backdrop = np.median(border, axis=0)
    hard = biggest(key_out(color, backdrop, 0.18, 0.42) > 0.5)
    # The soft edge: the keyed alpha inside a 3 px band round the leaf's outline, whole inside, nothing outside.
    inside = ndimage.binary_erosion(hard, iterations=3)
    outside = ~ndimage.binary_dilation(hard, iterations=3)
    alpha = key_out(color, backdrop, 0.18, 0.42)
    alpha = ndimage.gaussian_filter(alpha, 0.8)
    alpha[inside] = 1.0
    alpha[outside] = 0.0
    # Despill: the backdrop's share taken out of the edge texels (colour = alpha x leaf + (1 - alpha) x backdrop), and what
    # magenta is left in them (red and blue above green, which no leaf has) pulled down to the leaf's own colour beside them.
    a3 = np.clip(alpha, 0.05, 1.0)[..., None]
    rgb = np.clip((color - (1.0 - a3) * backdrop) / a3, 0.0, 1.0)
    # Every texel within 6 px of the outline (and all outside) takes the colour of the nearest texel well inside the leaf, mixed in
    # by how far out it is: no magenta rim, and no dark halo when the picture is made smaller.
    deep = ndimage.binary_erosion(hard, iterations=6)
    idx = ndimage.distance_transform_edt(~deep, return_distances=False, return_indices=True)
    nearest = rgb[idx[0], idx[1]]
    depth = ndimage.distance_transform_edt(hard)  # px from the outline, inside
    mix = np.clip(1.0 - depth / 6.0, 0.0, 1.0)[..., None]
    rgb = rgb * (1.0 - mix) + nearest * mix

    # 2. Crop to the leaf + margin, kept in proportion, centred in the square, the stem down.
    x0, y0, x1, y1 = box(alpha > 0.02)
    w, h = x1 - x0, y1 - y0
    scale = (SIZE - 2 * MARGIN) / max(w, h)
    tw, th = max(1, round(w * scale)), max(1, round(h * scale))
    ox, oy = (SIZE - tw) // 2, (SIZE - th) // 2

    def place(img, fill):
        crop = img[y0:y1, x0:x1]
        if crop.ndim == 2:
            pil = Image.fromarray((np.clip(crop, 0, 1) * 65535).astype(np.uint16)).resize((tw, th), Image.LANCZOS)
            arr = np.asarray(pil, dtype=np.float64) / 65535.0
            out = np.full((SIZE, SIZE), fill, dtype=np.float64)
            out[oy:oy + th, ox:ox + tw] = arr
            return out
        chans = [place(crop_c, f) for crop_c, f in zip(np.moveaxis(img, 2, 0), fill)]
        return np.stack(chans, axis=2)

    alpha_s = np.clip(place(alpha, 0.0), 0.0, 1.0)
    # (the colour outside the leaf: the leaf's own mean green, never the backdrop, so the smaller sizes never bleed a rim)
    mean = (rgb * alpha[..., None]).sum(axis=(0, 1)) / max(alpha.sum(), 1e-6)
    rgb_s = np.clip(place(rgb, tuple(mean)), 0.0, 1.0)
    solid = alpha_s > 0.5
    idx = ndimage.distance_transform_edt(~ndimage.binary_erosion(solid, iterations=2), return_distances=False, return_indices=True)
    rgb_s = np.where((alpha_s > 0.98)[..., None], rgb_s, rgb_s[idx[0], idx[1]])

    # 3. Translucency: the backlit leaf's own outline (keyed against its white), its box matched to the colour leaf's, grey, 0..1.
    bborder = np.concatenate([back[:24].reshape(-1, 3), back[-24:].reshape(-1, 3), back[:, :24].reshape(-1, 3), back[:, -24:].reshape(-1, 3)])
    bmask = biggest(key_out(back, np.median(bborder, axis=0), 0.10, 0.25) > 0.5)
    bx0, by0, bx1, by1 = box(bmask)
    grey = back @ np.array([0.2126, 0.7152, 0.0722])
    crop = grey[by0:by1, bx0:bx1]
    tl = np.asarray(Image.fromarray((np.clip(crop, 0, 1) * 65535).astype(np.uint16)).resize((tw, th), Image.LANCZOS), dtype=np.float64) / 65535.0
    trans = np.zeros((SIZE, SIZE))
    trans[oy:oy + th, ox:ox + tw] = tl
    core = ndimage.binary_erosion(solid, iterations=3)
    lo, hi = np.percentile(trans[core], 1.0), np.percentile(trans[core], 99.5)
    trans = np.clip((trans - lo) / max(hi - lo, 1e-6), 0.0, 1.0)
    idx = ndimage.distance_transform_edt(~core, return_distances=False, return_indices=True)
    trans = np.where(core, trans, trans[idx[0], idx[1]])  # the white backdrop never leaks in at the edge

    # 4. Normal map: Sobel of the colour's luminance, low strength: only the veins stand out.
    lum = rgb_s @ np.array([0.2126, 0.7152, 0.0722])
    lum = ndimage.gaussian_filter(lum, 0.7)
    strength = 2.2
    dx = ndimage.sobel(lum, axis=1) / 8.0 * strength
    dy = ndimage.sobel(lum, axis=0) / 8.0 * strength
    # (the veins are LIGHTER and stand proud of the blade: height = luminance; +x right, +y up the image, as glTF's normal maps)
    n = np.stack([-dx, dy, np.ones_like(lum)], axis=2)
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    n[~core] = [0.0, 0.0, 1.0]

    os.makedirs(OUT, exist_ok=True)
    to8 = lambda a: (np.clip(a, 0.0, 1.0) * 255.0 + 0.5).astype(np.uint8)
    Image.fromarray(np.dstack([to8(rgb_s), to8(alpha_s)]), "RGBA").save(os.path.join(OUT, "leaf_albedo.png"))
    Image.fromarray(to8(n * 0.5 + 0.5), "RGB").save(os.path.join(OUT, "leaf_normal.png"))
    Image.fromarray(np.dstack([to8(trans)] * 3), "RGB").save(os.path.join(OUT, "leaf_trans.png"))

    # Where the leaf lies in the square, and its midrib (the stem's column at the foot, the tip's at the top).
    lx0, ly0, lx1, ly1 = box(solid)
    foot = np.nonzero(solid[ly1 - 6:ly1].any(axis=0))[0]
    tip = np.nonzero(solid[ly0:ly0 + 6].any(axis=0))[0]
    meta = {
        "about": "tools/scripts/fx/make_leaf_textures.py: the leaf's box in leaf_albedo.png as uv (v down the image), its width / height, the midrib's u",
        "u0": round((lx0 - 2) / SIZE, 5), "u1": round((lx1 + 2) / SIZE, 5), "v0": round((ly0 - 2) / SIZE, 5), "v1": round((ly1 + 2) / SIZE, 5),
        "aspect": round((lx1 - lx0 + 4) / (ly1 - ly0 + 4), 5),
        "midribU": round(float((foot.mean() + tip.mean()) / 2.0 + 0.5) / SIZE, 5),
        "cover": round(float(solid.mean()), 5),
    }
    json.dump(meta, open(os.path.join(OUT, "leaf.json"), "w", encoding="utf-8"), indent=1)

    # The check sheet: albedo over grey, black and white (the edge), the normal, the translucency.
    def over(bg):
        return to8(rgb_s * alpha_s[..., None] + np.array(bg) * (1.0 - alpha_s[..., None]))
    sheet = np.concatenate([over((0.5, 0.5, 0.5)), over((0.0, 0.0, 0.0)), over((1.0, 1.0, 1.0)), to8(n * 0.5 + 0.5), np.dstack([to8(trans)] * 3)], axis=1)
    Image.fromarray(sheet, "RGB").save(os.path.join(OUT, "preview.png"))

    edge = (alpha_s > 0.02) & (alpha_s < 0.98)
    e = rgb_s[ndimage.binary_dilation(edge, iterations=1) & (alpha_s > 0.02)]
    magenta = float(np.mean(np.minimum(e[:, 0], e[:, 2]) - e[:, 1]))
    print(f"backdrop {np.round(backdrop * 255).astype(int).tolist()}, leaf {w} x {h} px -> {tw} x {th} in {SIZE} x {SIZE}")
    print(f"cover {meta['cover']:.3f}, aspect {meta['aspect']:.3f}, midrib u {meta['midribU']:.4f}")
    print(f"edge texels {int(edge.sum())}; magenta left in them (min(R, B) - G, mean): {magenta:+.3f} (below 0 = none)")
    print(f"translucency: blade median {np.median(trans[core]):.2f}, darkest 1% {np.percentile(trans[core], 1):.2f}")


if __name__ == "__main__":
    main()
