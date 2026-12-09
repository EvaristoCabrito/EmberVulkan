"""Video -> sprite, the edge refined by ViTMatte (hustvl/vitmatte-base-composition-1k, MIT; the user, 2026-12-05: "Isoldes walk down has
really bad white all around her", on ViTMatte refining only the uncertain border of the matte we have: "might help her").

For each frame of a matted video folder (video_matte.py's src-NNNN.png + alpha-NNNN.png): a trimap from that matte — sure figure where
the matte is solid more than `--inner` px inside its edge, sure wall more than `--outer` px outside it, the band between unknown — and
ViTMatte decides every pixel of the band at the figure's own pixel size (the figure's box, no scaling). Writes <out>/alpha-NNNN.png and
<out>/src-NNNN.png (a hard link to the video frame), so a clip's `src` can point at <out> and video_sprite.py cuts it as any matte.
Resumable: frames already written are skipped. Waits, before each frame, while any video_matte.py runs (one matte at a time).

    build/hrmatte-venv/Scripts/python.exe tools/scripts/sprites/vit_matte.py <matte folder> <out dir> [--inner 8] [--outer 20]
        [--threads 12] [--only a,b]
"""
import argparse
import glob
import os
import shutil
import subprocess
import time

import numpy as np
import torch
from PIL import Image, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
MODEL = os.path.join(ROOT, "build", "models", "vitmatte-base-composition-1k")


def line_on():
    """The status app's line is running (build/heavy-turn/turn.json written in the last 15 s): it gives the turns."""
    try:
        import json
        t = json.load(open(os.path.join(ROOT, "build", "heavy-turn", "turn.json"), encoding="utf-8"))
        return time.time() - (t.get("at") or 0) < 15
    except (OSError, ValueError):
        return False


def matte_running():
    ps = ("Get-CimInstance Win32_Process -Filter \"Name='python.exe'\" | ? { $_.CommandLine -match 'video_matte\\.py' } | "
          "% { $_.ProcessId }")
    return bool(subprocess.run(["powershell", "-NoProfile", "-Command", ps], capture_output=True, text=True).stdout.strip())


def trimap(alpha, inner, outer):
    solid = Image.fromarray(((alpha > 247) * 255).astype(np.uint8))
    some = Image.fromarray(((alpha > 8) * 255).astype(np.uint8))
    fg = np.asarray(solid.filter(ImageFilter.MinFilter(2 * inner + 1))) > 0
    bg = np.asarray(some.filter(ImageFilter.MaxFilter(2 * outer + 1))) == 0
    t = np.full(alpha.shape, 128, np.uint8)
    t[fg] = 255
    t[bg] = 0
    return t


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("folder")
    ap.add_argument("out")
    ap.add_argument("--inner", type=int, default=8)
    ap.add_argument("--outer", type=int, default=20)
    ap.add_argument("--threads", type=int, default=12)
    ap.add_argument("--only", default="", help="frame numbers a,b,c (a test)")
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    # build/video-cut/matte-threads.txt, the one number every matte reads, over --threads (the user, 2026-12-07: "baixar para 10")
    t = open(os.path.join(ROOT, "build", "video-cut", "matte-threads.txt")).read().strip() \
        if os.path.exists(os.path.join(ROOT, "build", "video-cut", "matte-threads.txt")) else ""
    torch.set_num_threads(int(t) if t.isdigit() and int(t) > 0 else a.threads)
    from transformers import VitMatteForImageMatting, VitMatteImageProcessor
    proc = VitMatteImageProcessor.from_pretrained(MODEL)
    model = VitMatteForImageMatting.from_pretrained(MODEL).float().eval()
    srcs = sorted(glob.glob(os.path.join(a.folder, "src-*.png")))
    if a.only:
        srcs = [s for s in srcs if int(os.path.basename(s)[4:8]) in {int(v) for v in a.only.split(",")}]
    t0, done = time.time(), 0
    for src in srcs:
        n = os.path.basename(src)[4:8]
        out = os.path.join(a.out, f"alpha-{n}.png")
        if os.path.exists(out):
            continue
        # holding the heavy turn: the only heavy job; while the status app's line runs, the line alone decides (the user, 2026-12-07:
        # "você nao vai travar processos quando eu estou mandando rodar")
        while not os.environ.get("HEAVY_TURN_HELD") and not line_on() and matte_running():
            time.sleep(60)
        im = Image.open(src).convert("RGB")
        gen = np.asarray(Image.open(os.path.join(a.folder, f"alpha-{n}.png")).convert("L"))
        t = trimap(gen, a.inner, a.outer)
        res = np.where(t == 255, 255, 0).astype(np.uint8)
        ys, xs = np.nonzero(t > 0)
        if len(ys):
            m = 32
            x0, x1 = max(int(xs.min()) - m, 0), min(int(xs.max()) + 1 + m, im.width)
            y0, y1 = max(int(ys.min()) - m, 0), min(int(ys.max()) + 1 + m, im.height)
            part, tp = im.crop((x0, y0, x1, y1)), Image.fromarray(t[y0:y1, x0:x1])
            inputs = proc(images=part, trimaps=tp, return_tensors="pt")
            with torch.inference_mode():
                al = model(**inputs).alphas[0, 0].numpy()[:y1 - y0, :x1 - x0]
            band = t[y0:y1, x0:x1] == 128
            sub = res[y0:y1, x0:x1]
            sub[band] = (np.clip(al[band], 0, 1) * 255 + 0.5).astype(np.uint8)
        Image.fromarray(res).save(out + ".tmp.png")
        os.replace(out + ".tmp.png", out)
        link = os.path.join(a.out, f"src-{n}.png")
        if not os.path.exists(link):
            try:
                os.link(src, link)
            except OSError:
                shutil.copyfile(src, link)
        done += 1
        print(f"{a.out}: frame {n} ({done} done of {len(srcs)}, {(time.time() - t0) / done:.1f} s a frame)", flush=True)


if __name__ == "__main__":
    # one heavy job at a time on the PC (the user, 2026-12-05, after the PC shut itself down: "stop doing all heavy processes at once")
    import sys
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import heavy_turn
    heavy_turn.enter(os.path.basename(__file__) + " " + " ".join(sys.argv[1:2]))
    main()
