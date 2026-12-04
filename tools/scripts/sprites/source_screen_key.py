"""Opt-in source-screen matte: the exact natural gold-light cut approved on 2026-12-04.

Keeps the existing BiRefNet matte and edge_key pipeline. Fits only the studio wall;
never grades the character or assigns a colour to the effect. No other clip opts in.
"""
import numpy as np
from scipy import ndimage


def source_screen_key(rgb, alpha, key, edge_key):
    f = rgb.astype(np.float32)
    h, w = alpha.shape
    sample = np.zeros(alpha.shape, bool)
    for x0, y0, x1, y1 in key["wallSamples"]:
        sample[y0:y1, x0:x1] = True
    if not sample.any():
        raise ValueError("sourceScreen needs measured unobstructed wall samples")
    bg = np.median(f[sample], axis=0)
    gray = f.mean(-1)
    chroma = f - gray[..., None]
    bg_chroma = bg - bg.mean()
    valid = ((ndimage.maximum_filter(alpha, 41) < 8)
             & (np.abs(chroma - bg_chroma).max(-1) < 5)
             & (np.abs(gray - bg.mean()) < 30))
    ys, xs = np.nonzero(valid)
    if len(ys) < 100:
        raise ValueError("sourceScreen: too little neutral wall; do not guess a background")
    sel = np.random.default_rng(1).choice(len(ys), min(len(ys), 20000), replace=False)

    def basis(y, x):
        u, v = x / w * 2 - 1, y / h * 2 - 1
        return np.stack([u ** j * v ** k for j in range(5) for k in range(5 - j)], -1)

    mat = basis(ys[sel].astype(float), xs[sel].astype(float))
    values = f[ys[sel], xs[sel]]
    for _ in range(3):
        coef = np.linalg.lstsq(mat, values, rcond=None)[0]
        residual = np.abs(mat @ coef - values).max(-1)
        keep = residual < max(3, float(np.median(residual)) * 3)
        mat, values = mat[keep], values[keep]
    gy, gx = np.mgrid[:h, :w]
    plate = np.clip(basis(gy.astype(float), gx.astype(float)) @ coef, 0, 254).astype(np.float32)
    dark = np.clip((plate.mean(-1) - gray - 5) / 20, 0, 1)
    body_alpha = np.round(alpha * dark).astype("uint8")
    body_alpha[int(key["bodyFloor"]):] = 0
    solid = ndimage.binary_fill_holes(ndimage.binary_closing(body_alpha > 128, iterations=3))
    body_alpha = np.maximum(body_alpha, np.where(solid, alpha, 0).astype("uint8"))
    body = edge_key(rgb, body_alpha, plate)

    c, wall = f / 255, plate / 255
    light = np.clip((c - wall) / np.maximum(1 - wall, .03), 0, 1)
    delta = f - plate
    excess = np.minimum(delta[..., 0] - delta[..., 2], delta[..., 1] - delta[..., 2])
    warm = (np.clip((excess - 3) / 8, 0, 1)
            * np.clip((np.minimum(delta[..., 0], delta[..., 1]) - 2) / 8, 0, 1))
    near = ndimage.maximum_filter(warm, size=61)
    hot = np.clip((gray - plate.mean(-1) - 10) / 20, 0, 1) * near
    fx_mask = np.maximum(warm, hot)
    peak = light.max(-1)
    light_alpha = np.clip((peak - .08) / .92, 0, 1) * fx_mask
    colour = light / np.maximum(peak[..., None], 1e-6) * 255
    ab = body[..., 3] / 255
    out_alpha = ab + light_alpha * (1 - ab)
    out_colour = ((body[..., :3] * ab[..., None]
                   + colour * (light_alpha * (1 - ab))[..., None])
                  / np.maximum(out_alpha[..., None], 1e-6))
    # Quantize exactly as the approved test before the usual crop/quality stages.
    return np.round(np.dstack([out_colour, out_alpha * 255])).clip(0, 255).astype("uint8").astype(np.float32)
