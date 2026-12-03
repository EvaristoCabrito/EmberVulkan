"""The frame zero check (the user, 2026-11-29: "lets mark down the frame zero system for future prompting and sprite building";
docs/SPRITE_STANDARD.md "O sistema do quadro zero"). Before a new video of a unit is cut: does it start and end on its own first frame,
and is its first frame the idle's frame 0?

    python -I tools/scripts/sprites/frame_zero_check.py <idle video> <video> [<video> ...] [--at <video>=<frame>,<frame> ...]

THE NUMBER IS ONLY A HINT; THE PICTURE DECIDES (the user, 2026-11-30, after I called eight wolf videos bad on the number alone: "DID YOU
EVER LOOK ... BEFORE TELLING ME TO DO THIS SHIT ???? THEY ALL MATCH"). A move that ends a little further along the floor, a head turned
a little, fur in the wind or a light that drifts all raise the number while the stance is the same, and the game centres every pose on
its feet anyway. So it writes a picture: the idle's frame 0 beside each video's first and last frame (and any --at frames, e.g. the
middle of a two-move video), the idle's outline drawn faint over each. Look at it before saying a word; never tell him a video fails
from the number.

Each video read whole in gray at 480x270 (videos made from the same reference picture, as one batch). The normal step is the median
over the videos of each one's 90th percentile of neighbour-frame differences; every number is told as a multiple of it (Garam,
2026-11-29, all good: IdleV2 0.46x, Emote 0.49x / 0.37x, GreatSlash 0.77x / 0.39x, ShieldBashV2 1.26x / 0.35x). The picture:
build/video-cut/frame-zero-check.png (or --out).
"""
import os
import subprocess
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))


def load(path):
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", path, "-vf", "scale=480:270:force_original_aspect_ratio=decrease,pad=480:270:(ow-iw)/2:(oh-ih)/2:color=gray", "-f", "rawvideo", "-pix_fmt", "gray", "-"],
                         capture_output=True).stdout
    return np.frombuffer(raw, np.uint8).reshape(-1, 270, 480).astype(np.float32)


def rgb(path, n):
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", path, "-vf", f"select=eq(n\\,{n}),scale=480:270:force_original_aspect_ratio=decrease,pad=480:270:(ow-iw)/2:(oh-ih)/2:color=gray", "-frames:v", "1", "-f", "rawvideo",
                          "-pix_fmt", "rgb24", "-"], capture_output=True).stdout
    return np.frombuffer(raw, np.uint8).reshape(270, 480, 3)


def main():
    args, at, out = [], {}, os.path.join(ROOT, "build", "video-cut", "frame-zero-check.png")
    it = iter(sys.argv[1:])
    for a in it:
        if a == "--at":
            k, v = next(it).rsplit("=", 1)
            at[os.path.basename(k)] = [int(x) for x in v.split(",")]
        elif a == "--out":
            out = next(it)
        else:
            args.append(a)
    if len(args) < 2:
        raise SystemExit(__doc__)
    idle_p, others = args[0], args[1:]
    vids = {p: load(p) for p in [idle_p] + others}
    step = float(np.median([np.percentile(np.abs(np.diff(a, axis=0)).mean((1, 2)), 90) for a in vids.values()]))
    zero = vids[idle_p][0]
    print(f"normal step {step:.2f}  (a hint only: look at {out})")
    rows = []
    for p, a in vids.items():
        frames = [0] + at.get(os.path.basename(p), []) + [len(a) - 1]
        nums = [np.abs(zero - a[i]).mean() / step for i in frames]
        print(f"{os.path.basename(p):44s} {len(a):4d} frames  " + "  ".join(f"{i}: {x:.2f}x" for i, x in zip(frames, nums)))
        rows.append((p, frames, nums))
    # the picture: the idle's frame 0, then each video's frames, the idle's outline faint over each
    edge = np.abs(np.gradient(zero)[0]) + np.abs(np.gradient(zero)[1]) > 28
    font = ImageFont.truetype(r"C:\Windows\Fonts\arial.ttf", 16)
    cols = max(len(f) for _, f, _ in rows)
    sheet = Image.new("RGB", (480 * (cols + 1), 270 * len(rows)), (40, 40, 40))
    d = ImageDraw.Draw(sheet)
    z = rgb(idle_p, 0)
    for r, (p, frames, nums) in enumerate(rows):
        sheet.paste(Image.fromarray(z), (0, r * 270))
        d.text((6, r * 270 + 4), "idle frame 0", fill=(255, 255, 0), font=font)
        for c, (i, x) in enumerate(zip(frames, nums), 1):
            im = rgb(p, i).copy()
            im[edge] = (im[edge] * 0.4 + np.array([90, 170, 255]) * 0.6).astype(np.uint8)
            sheet.paste(Image.fromarray(im), (c * 480, r * 270))
            d.text((c * 480 + 6, r * 270 + 4), f"{os.path.basename(p)[:30]} {i}  ({x:.2f}x)", fill=(255, 255, 0), font=font)
    sheet.save(out)
    print(out)


if __name__ == "__main__":
    main()
