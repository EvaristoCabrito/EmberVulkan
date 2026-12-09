"""Video -> sprite, the hair's own matte (the user, 2026-12-05, Vespera v3: of video | matte | HR matte he chose the HR one, "sim a
terceira"; "o tamanho high do jogo é around 1080 pixels, might be better to do in the size it goes in"; "I dont mind longer waits for
better results"). BiRefNet HR matting on the head band of every frame of a matted video folder, at the band's own pixel size (576 px
kept the strands as the video has them; 2048 gave a grey glow round them, 2026-12-05 measured on VesperaPainReact).

Reads <folder>/src-NNNN.png and alpha-NNNN.png (video_matte.py's), finds the figure's top and the head's middle in each frame from
that alpha, crops a square of `--box` px (multiple of 32; 640 at 1080p) from 64 px above the top, runs the model on it at that same
size and writes <out>/alpha-NNNN.png at the frame's size (clear outside the square). video_sprite.py's `hairMatte` lays it in.
Resumable: frames already written are skipped. Waits, before each frame, while any video_matte.py runs (one matte on the PC at a time;
this script's own name never holds anyone else's turn).

    build/hrmatte-venv/Scripts/python.exe tools/scripts/sprites/hair_hr_matte.py <matte folder> <out dir> [--box 640] [--threads 12]
        [--band 450]
"""
import argparse
import glob
import os
import subprocess
import time

import numpy as np
import torch
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
MODEL = os.path.join(ROOT, "build", "models", "birefnet-hr-matting")
MEAN = np.array([0.485, 0.456, 0.406], np.float32)
STD = np.array([0.229, 0.224, 0.225], np.float32)
SETTING = os.path.join(ROOT, "build", "video-cut", "matte-threads.txt")


def setting_threads(asked):
    """build/video-cut/matte-threads.txt, the one number every matte reads (video_matte.py reads it too), over the --threads each
    script passes (the user, 2026-12-07, after the PC switched itself off at 3:37 AM under the Voss HR on 12 threads: "baixar para 10")."""
    try:
        t = open(SETTING).read().strip()
        return int(t) if t.isdigit() and int(t) > 0 else asked
    except OSError:
        return asked


def line_on():
    """The status app's line is running (build/heavy-turn/turn.json written in the last 15 s): it gives the turns."""
    try:
        import json
        t = json.load(open(os.path.join(ROOT, "build", "heavy-turn", "turn.json"), encoding="utf-8"))
        return time.time() - (t.get("at") or 0) < 15
    except (OSError, ValueError):
        return False


def matte_running():
    """Any other heavy job on the PC (the user, 2026-12-05 11:16 AM, after the PC went down with Vespera's and Voss's HR running beside
    the other queues' mattes and cuts: "stop fucking doing all heavy processes at once"): a matte, a cut, another HR or ViTMatte run,
    a cook or a build. This one (and the venv launcher that started it) aside."""
    me, parent = os.getpid(), os.getppid()
    ps = ("Get-CimInstance Win32_Process | ? { ($_.Name -eq 'python.exe' -and $_.CommandLine -match "
          "'video_matte\\.py|video_sprite\\.py|hair_hr_matte\\.py|vit_matte\\.py|[^_]hr_matte\\.py') -or "
          "$_.Name -in 'Cooker.exe','cl.exe','link.exe' } | % { '' + $_.ProcessId + ' ' + $_.ParentProcessId }")
    rows = [r.split() for r in subprocess.run(["powershell", "-NoProfile", "-Command", ps], capture_output=True, text=True).stdout.split("\n")
            if len(r.split()) == 2]
    return any(int(p) not in (me, parent) and int(pp) != me for p, pp in rows)


def head_box(alpha, box, band):
    """The square over the head: from 64 px above the figure's top, centred on the figure's middle in its top `band` rows."""
    h, w = alpha.shape
    solid = alpha > 128
    rows = np.nonzero(solid.any(1))[0]
    if not len(rows):
        return None
    top = int(rows[0])
    cols = np.nonzero(solid[top:top + band].any(0))[0]
    cx = int((cols[0] + cols[-1]) // 2)
    x0 = min(max(cx - box // 2, 0), w - box)
    y0 = min(max(top - 64, 0), h - box)
    return x0, y0, x0 + box, y0 + box


def figure_box(alpha, w_img, h_img, margin=48):
    """`--whole` (the user, 2026-12-05: "porque nao faz HR em tudo se vai ficar melhor eu espero"): the figure's whole box plus `margin`,
    each side a multiple of 32 (the model's step), inside the frame: the model sees the figure at its own pixel size."""
    ys, xs = np.nonzero(alpha > 8)
    if not len(ys):
        return None
    def span(lo, hi, size):
        lo, hi = max(lo - margin, 0), min(hi + margin, size)
        n = min(-(-(hi - lo) // 32) * 32, size // 32 * 32)
        lo = min(max((lo + hi - n) // 2, 0), size - n)
        return lo, lo + n
    x0, x1 = span(int(xs.min()), int(xs.max()) + 1, w_img)
    y0, y1 = span(int(ys.min()), int(ys.max()) + 1, h_img)
    return x0, y0, x1, y1


def run(model, part):
    x = np.asarray(part, np.float32) / 255
    x = torch.from_numpy(((x - MEAN) / STD).transpose(2, 0, 1)[None].copy())
    with torch.inference_mode():
        return model(x)[-1].sigmoid()[0, 0].numpy()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("folder")
    ap.add_argument("out")
    ap.add_argument("--box", type=int, default=640)
    ap.add_argument("--band", type=int, default=450)
    ap.add_argument("--threads", type=int, default=12)
    ap.add_argument("--only", default="", help="frame numbers a,b,c (a test)")
    ap.add_argument("--whole", action="store_true", help="the whole figure, not the head band")
    ap.add_argument("--no-wait", action="store_true",
                    help="run beside other mattes (the user, 2026-12-05, Vespera's HR held back all night by the matte queue: "
                         "\"you can start her now\")")
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    torch.set_num_threads(setting_threads(a.threads))
    from transformers import AutoModelForImageSegmentation
    model = AutoModelForImageSegmentation.from_pretrained(MODEL, trust_remote_code=True)
    model.float()  # its weights ship in half precision; the CPU runs full precision
    model.eval()
    srcs = sorted(glob.glob(os.path.join(a.folder, "src-*.png")))
    if a.only:
        srcs = [s for s in srcs if int(os.path.basename(s)[4:8]) in {int(v) for v in a.only.split(",")}]
    t0, done = time.time(), 0
    for src in srcs:
        n = os.path.basename(src)[4:8]
        out = os.path.join(a.out, f"alpha-{n}.png")
        if os.path.exists(out):
            continue
        if torch.get_num_threads() != setting_threads(a.threads):
            torch.set_num_threads(setting_threads(a.threads))   # changed in the file while it runs: from the next frame on
        # holding the heavy turn (heavy_turn.py) it is the only heavy job: the others it would see here only wait for it (2026-12-05
        # 11:35 AM: the Voss HR stood still on frame 93 because the cuts waiting in the heavy turn count as "running")
        # ... and while the status app's line runs (turn.json fresh) the line alone decides (the user, 2026-12-07: "você nao vai travar
        # processos quando eu estou mandando rodar", "this fucking line doesnt follow my orders": with a cut always running in the other
        # line, this wait held a played HR matte forever)
        while not a.no_wait and not os.environ.get("HEAVY_TURN_HELD") and not line_on() and matte_running():
            time.sleep(60)
        im = Image.open(src).convert("RGB")
        gen = np.asarray(Image.open(os.path.join(a.folder, f"alpha-{n}.png")).convert("L"))
        b = figure_box(gen, im.width, im.height) if a.whole else head_box(gen, a.box, a.band)
        full = Image.new("L", im.size, 0)
        if b:
            part = im.crop(b)
            try:
                y = run(model, part)
            except RuntimeError:
                # a box the model will not take as it is: the square of its longer side, then back to the box
                n = max(part.size)
                y = run(model, part.resize((n, n), Image.BICUBIC))
                y = np.asarray(Image.fromarray(np.clip(y, 0, 1).astype(np.float32), "F").resize(part.size, Image.BICUBIC))
            full.paste(Image.fromarray((np.clip(y, 0, 1) * 255 + 0.5).astype(np.uint8)), b[:2])
        full.save(out + ".tmp.png")
        os.replace(out + ".tmp.png", out)
        done += 1
        print(f"{a.out}: frame {n} ({done} done of {len(srcs)}, {(time.time() - t0) / done:.1f} s a frame)", flush=True)


if __name__ == "__main__":
    # one heavy job at a time on the PC (the user, 2026-12-05, after the PC shut itself down: "stop doing all heavy processes at once")
    import sys
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import heavy_turn
    heavy_turn.enter(os.path.basename(__file__) + " " + " ".join(sys.argv[1:2]))
    main()
