"""A set's "headShift" (docs/SPRITE_STANDARD.md, "Cabeça onde o parado tem"), read from the frames already cut, no recut:
each standing pose's head centre at its first and its last frame against the idle's (the median over the idle), in world units, and
the shift that puts it where the idle has it. The head: under its top (video_sprite.hood_top, which already leaves a thin spear or
staff tip out), each row's widest solid run (the head; an upright weapon beside it is a thin run of its own), the median middle of
those rows over ~0.22 units. Prints the "headShift" to put in the set's entry in content/sprite-overrides.json.

    python -I tools/scripts/sprites/head_shift.py <set> <version> <idle clip> <clip> [<clip> ...]
    python -I tools/scripts/sprites/head_shift.py aldric-veo r01 base atk cast hit death turn-back cast-back
    python -I tools/scripts/sprites/head_shift.py --center embered-vanguard - base atk move ...

--center (the user, 2026-11-28, the Telesm and the Embered Vanguard standing between two hexes: "make sure he stays centered on the
HEX never in middle like this"): every pose's head (a creature's: the widest part under its top, the Telesm's shell) moved to the
card's centre, the idle too, so the body stands over the middle of its hex whatever a sword or a tentacle widens the frame by. The
version "-": each clip's frames from its cut-result pattern.
"""
import glob
import json
import os
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from video_sprite import hood_top  # noqa: E402

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))


def head_x(path, upp):
    a = np.asarray(Image.open(path))[..., 3] > 128
    t = hood_top(a.astype(np.uint8) * 255)
    xs = []
    for y in range(t + 4, t + int(0.22 / upp)):
        row = np.concatenate([[False], a[y], [False]])
        d = np.diff(row.astype(np.int8))
        s, e = np.nonzero(d == 1)[0], np.nonzero(d == -1)[0]
        if len(s):
            k = int(np.argmax(e - s))
            xs.append((s[k] + e[k]) / 2)
    return (float(np.median(xs)) - a.shape[1] / 2) * upp


def main():
    args = sys.argv[1:]
    center = "--center" in args
    args = [a for a in args if a != "--center"]
    key, version, idle, *clips = args
    d = os.path.join(ROOT, "content", "sprites", key)
    res = json.load(open(os.path.join(d, "cut-result.json"), encoding="utf-8"))["clips"]

    def frames(clip):
        if version == "-":
            pat = res[clip]["pattern"]
            return sorted(glob.glob(os.path.join(ROOT, pat.replace("{}", "*"))), key=lambda f: int(f.rsplit("-", 1)[1][:-4]))
        return sorted(glob.glob(os.path.join(d, f"{clip}-{version}", f"{clip}-*.png")), key=lambda f: int(f.rsplit("-", 1)[1][:-4]))

    def upp(clip, fs):
        return res[clip]["box"]["w"] / Image.open(fs[0]).width

    fs = frames(idle)
    at = float(np.median([head_x(f, upp(idle, fs)) for f in fs[:: max(1, len(fs) // 20)]]))
    print(f"{idle}: head {at:+.4f}")
    out = {}
    if center:
        out[idle] = [round(-at, 4), round(-at, 4)]
        at = 0.0
    for c in clips:
        fs = frames(c)
        u = upp(c, fs)
        h0, h1 = head_x(fs[0], u), head_x(fs[-1], u)
        out[c] = [round(at - h0, 4), round(at - h1, 4)]
        print(f"{c}: head first {h0:+.4f} last {h1:+.4f} -> shift {out[c]}")
    print(json.dumps({"headShift": out}))


if __name__ == "__main__":
    main()
