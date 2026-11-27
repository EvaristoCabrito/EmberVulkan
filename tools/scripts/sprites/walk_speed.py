"""How far each walk clip's body goes over the ground, frame by frame, as its video plays (the user, 2026-11-27: "eu quero os
personagens andando no mesmo ritmo natural dos videos, não importa como, não importa o método"; before: 2026-11-26 3 AM "they must
move like in the videos period").

The walk videos are walks in place: the body stays put (video_sprite.py holds it) and the foot on the ground slides back under it at
the speed the body would walk. So the ground a body covers from one frame to the next is how far its planted foot slides then.

Read by footfalls: the feet flat on the ground (the lowest 1.5 % of the figure's rows, a column counted where the foot fills 60 % of
them) are followed frame to frame while each keeps its width (a foot coming down on its heel or rolling off its toe is left out), and
each footfall's slide is fitted over the frames around each moment (5 frames). The slide of each moment is the median of the backward
footfalls then (a hem or a tail resting on the ground, standing still under the body, is not a foot: under a quarter of the clip's
usual slide is left out); a moment with no foot flat on the ground takes the line between its neighbours, around the loop; the whole is
smoothed over 0.3 s (the jitter of the edges, never the video's own changes of pace: Voss starts dragging his feet and then walks,
Isolde slows down over her walk, and the body does the same). Every measure is in seconds, so a clip reads alike whatever its frames
a second; a frame's seconds are how long the game holds it (frame_seconds: the pace's runs), never the pace's length over the
frames (a 36-frame walk held 10 ticks a frame and repeated four times in its 6 s sample plays at 24 a second, not 6). Read only where it holds: at least 3 backward footfalls and a foot flat on the
ground in 40 % of the moments. A unit's Média / Leve copies need no table of their own: the game plays them on the full clip's clock
and reads the full clip's table. A 36-frame walk often shows one or two footfalls: it keeps one speed (the strip's). A sheet of under
36 drawings (the old 4-12 drawing walks) is not read at all: it keeps the numbers it has.

Written:
  content/data/walk-ground.json   "set/clip": the ground covered at the start of each frame of the full clip (world units at the
                                  unit's size 1), one more at the end: a whole loop. Side walks whose footfalls could be read.
  content/data/walk-speeds.json   "set/clip": world units a second (the clip's whole ground over its seconds), every walk pose; the
                                  up / down walks (their feet slide toward or away from the camera) take their unit's side walks'
                                  mean: the same gait. A side walk whose footfalls cannot be read keeps the old strip reading (the
                                  median shift of the foot strip between frames). A unit under 0.15 units/s (placeholders drawn at
                                  1-2 fps) is left out and walks at the game's step.
  (copies of both in build/scenes)
The game (MapStage.h walkGround / walkTicks / walkClockAt / walkSpeedAt) lays the table on the clip's own playback (its pace, in
the order and for the time the game shows each frame) and moves the unit as far as the table says while the clip plays at its own
speed, so the planted foot stays where it was put down. Run again after any new walk clip.

    python -I tools/scripts/sprites/walk_speed.py [--show] [--dry] [unit ...]
"""
import json
import os
import sys

import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
GAME = os.path.join(ROOT, "content", "assets", "game")
SIDE = ("walk", "walkLeft", "walkSide")
UPDOWN = ("walkUp", "walkDown", "walkBack", "walkFront")
FOOT_ROWS = 0.015   # the strip the planted foot lies in: this share of the figure's height above the ground row
FOOT_FILL = 0.6     # a column is foot flat on the ground where it fills this share of the strip
FIT = 5             # frames of a 24-a-second video each moment's slide is fitted over (0.2 s)
SMOOTH = 7          # frames of a 24-a-second video the slide is smoothed over, around the loop (0.3 s)


def frame_seconds(pace, n):
    """How long the game holds each frame of a clip (seconds): the pace's runs of one frame (ticks of 1/240 s), the first and the
    last left out (they may be cut short), their median. Not the pace's length over the frames: many 36-frame walks hold each frame
    10 ticks and repeat four times in their 6 s sample (a 1.5 s loop played at 24 a second, read as 6 a second before)."""
    runs, last = [], None
    for f in pace:
        if f != last:
            runs.append(0)
            last = f
        runs[-1] += 1
    inner = runs[1:-1]
    if len(inner) >= 2:
        return float(np.median(inner)) / 240.0
    return len(pace) / 240.0 / max(1, n)


def frames_of(clip):
    f = clip["frames"]
    pat = f["pattern"] if os.path.isabs(f["pattern"]) else os.path.join(GAME, f["pattern"])
    start = f.get("start", 1)
    out = []
    for k in range(f["count"]):
        p = pat.replace("{}", str(start + k))
        if not os.path.exists(p):
            p = pat.replace("{}", str(k))
        out.append(p)
    return out


# --- The old reading, kept for the clips whose footfalls cannot be read (no foot flat on the ground). ---

def strip_profiles(alphas, width=480):
    """Column profile of the bottom strip of each frame (alpha), all frames at one width."""
    al = alphas
    h, w = al[0].shape
    rows = np.where(np.max(np.stack([x.max(axis=1) for x in al]), axis=0) > 64)[0]
    if len(rows) == 0:
        return None, w
    lows = [np.where(x.max(axis=1) > 64)[0].max() for x in al if (x.max(axis=1) > 64).any()]
    ground = int(np.median(lows))
    fig = ground - rows.min()
    top = max(0, ground - max(3, int(fig * 0.03)))
    prof = []
    for x in al:
        s = (x[top:ground + 1] > 64).sum(axis=0).astype(np.float32)
        prof.append(np.interp(np.linspace(0, w - 1, width), np.arange(w), s))
    return np.array(prof), w


def slide(prof, w, width=480):
    """Median shift (source pixels a frame) of the strip between neighbouring frames; None when the strip has no feet."""
    k = width / w
    maxs = int(width * 0.08)
    shifts = []
    for a, b in zip(prof[:-1], prof[1:]):
        if a.sum() < 3 or b.sum() < 3:
            continue
        best, bs = None, -1
        for s in range(-maxs, maxs + 1):
            if s >= 0:
                v = float(np.dot(a[s:], b[:width - s]))
            else:
                v = float(np.dot(a[:width + s], b[-s:]))
            if v > bs:
                bs, best = v, s
        shifts.append(best / k)
    if len(shifts) < 4:
        return None
    sh = np.array(shifts)
    sign = np.sign(np.median(sh)) or 1.0
    moving = sh[np.sign(sh) == sign]
    return float(np.median(np.abs(moving))) if len(moving) >= len(sh) * 0.4 else None


# --- Footfalls. ---

def contact_runs(al):
    """Per frame, the runs of columns where a foot lies flat on the ground: [(first column, last column)], and the figure's height."""
    lit = [np.where(x.max(axis=1) > 64)[0] for x in al]
    lit = [r for r in lit if len(r)]
    ground = int(np.median([r.max() for r in lit]))
    fig = ground - int(np.median([r.min() for r in lit]))
    n = max(3, int(round(fig * FOOT_ROWS)))
    top = ground - n + 1
    w = al[0].shape[1]
    out = []
    for x in al:
        on = np.concatenate([[0], ((x[top:ground + 1] > 64).sum(axis=0) >= FOOT_FILL * n).astype(np.int8), [0]])
        d = np.diff(on)
        s, e = np.where(d == 1)[0], np.where(d == -1)[0] - 1
        out.append([(float(a), float(b)) for a, b in zip(s, e) if b - a + 1 >= max(3, 0.012 * w)])
    return out, fig, w


def footfalls(runs, vmax, minlen=5, roll=1.25):
    """Each foot flat on the ground followed frame to frame while it keeps its width (within `roll` either way from one frame to the
    next): [[(frame, run), ...], ...]."""
    T = len(runs)
    used = [set() for _ in range(T)]
    out = []
    for t in range(T):
        for i, r in enumerate(runs[t]):
            if i in used[t]:
                continue
            tr = [(t, r)]
            used[t].add(i)
            u = t
            while u + 1 < T:
                cur = tr[-1][1]
                cw, cc = cur[1] - cur[0] + 1, (cur[0] + cur[1]) / 2
                v = cc - (tr[-2][1][0] + tr[-2][1][1]) / 2 if len(tr) >= 2 else 0.0
                best, bd = None, None
                for j, q in enumerate(runs[u + 1]):
                    if j in used[u + 1]:
                        continue
                    qw, qc = q[1] - q[0] + 1, (q[0] + q[1]) / 2
                    if not (1.0 / roll <= qw / cw <= roll) or abs(qc - cc) > vmax:
                        continue
                    d = abs(qc - (cc + v))
                    if bd is None or d < bd:
                        best, bd = j, d
                if best is None:
                    break
                used[u + 1].add(best)
                tr.append((u + 1, runs[u + 1][best]))
                u += 1
            if len(tr) >= minlen:
                out.append(tr)
    return out


def fit(tr, sgn=None):
    """Slide (px a frame) of a stretch of a footfall, fitted on its two edges. The point of a foot that stays put on the ground is the
    one sliding back fastest: the heel as the foot comes down onto it, the toe as the heel lifts off (the other edge rolls forward over
    it), either one while the foot lies flat. With the walk's backward sign `sgn`, that edge's slope; without it, the middle's."""
    t = np.array([a for a, _ in tr], np.float64)
    A = np.vstack([t, np.ones_like(t)]).T
    e = [float(np.linalg.lstsq(A, np.array([r[k] for _, r in tr], np.float64), rcond=None)[0][0]) for k in (0, 1)]
    if sgn is None:
        return (e[0] + e[1]) / 2
    return max(e[0] * sgn, e[1] * sgn) * sgn


def odd_frames(seconds, seconds_a_frame):
    n = max(3, int(round(seconds / seconds_a_frame)))
    return n if n % 2 else n + 1


def ground_slides(al, seconds_a_frame):
    """The planted foot's slide from each frame to the next (px, the last one back round to the first), or None; and a note.
    Every measure in seconds, so a clip reads the same whatever its frames a second (the Alta's 24, the 36-frame cuts' 6 over 6 s):
    the foot slides further between two frames 1/6 s apart and rolls more, and fewer frames hold a footfall."""
    runs, fig, w = contact_runs(al)
    N = len(al)
    at24 = seconds_a_frame * 24.0  # this clip's frame in frames of a 24-a-second video
    fit_n, smooth_n = odd_frames(FIT / 24.0, seconds_a_frame), odd_frames(SMOOTH / 24.0, seconds_a_frame)
    falls = footfalls(runs, vmax=w * min(0.4, 0.08 * at24), minlen=max(3, int(round(0.2 / seconds_a_frame))),
                      roll=1.25 ** min(at24, 2.5))
    if not falls:
        return None, "no foot flat on the ground"
    slopes = [(fit(tr), len(tr)) for tr in falls]
    still = 0.02 * fig * seconds_a_frame  # slower than this a second is a part standing still (2 % of the figure a second)
    moving = [(s, n) for s, n in slopes if abs(s) >= still]
    if not moving:
        return None, "nothing slides"
    sgn = -1.0 if sum(n for s, n in moving if s < 0) >= sum(n for s, n in moving if s > 0) else 1.0
    back = sorted((fit(tr, sgn) * sgn, len(tr)) for tr in falls if fit(tr) * sgn >= still)
    total, acc, usual = sum(n for _, n in back), 0, None
    for s, n in back:
        acc += n
        if acc >= total / 2:
            usual = s
            break
    vals = [[] for _ in range(N)]
    for tr in falls:
        for i in range(len(tr) - 1):
            lo, hi = max(0, i - (fit_n - 1) // 2), min(len(tr), i + fit_n // 2 + 2)
            if fit(tr) * sgn < still:
                continue  # a footfall that does not slide back (a hem, a tail, the foot in the air skimming forward)
            m = fit(tr[lo:hi], sgn) * sgn
            if m >= 0.25 * usual:
                vals[tr[i][0]].append(m)
    known = np.array([bool(v) for v in vals])
    if known.sum() < max(4, 0.4 * (N - 1)):
        return None, f"too few moments with a foot flat on the ground ({known.sum()} of {N})"
    steps = sum(1 for tr in falls if fit(tr) * sgn >= still)
    if steps < 3:
        return None, f"too few footfalls to read ({steps})"
    raw = np.array([np.median(v) if v else np.nan for v in vals])
    # the gaps (no foot flat on the ground; the seam from the last frame to the first): the line between the neighbours, around the loop
    idx = np.arange(N)
    k = idx[known]
    xs = np.concatenate([k - N, k, k + N])
    ys = np.concatenate([raw[known]] * 3)
    full = np.interp(idx, xs, ys)
    pad = smooth_n // 2
    ext = np.concatenate([full[-pad:], full, full[:pad]])
    sm = np.convolve(ext, np.ones(smooth_n) / smooth_n, mode="valid")
    sm = np.maximum(sm, 0.3 * sm.mean())  # never a standstill: the walk always gets on
    return sm, f"{known.sum()}/{N} moments read, usual {usual:.1f} px a frame, {steps} footfalls, w {w}"


def main():
    show = "--show" in sys.argv
    only = {a for a in sys.argv[1:] if not a.startswith("-")}
    man = {s["name"]: {c["name"]: c for c in s["clips"]} for s in
           json.load(open(os.path.join(ROOT, "build", "sprites", "battle.sprites.json"), encoding="utf-8"))["sets"]}
    roster = json.load(open(os.path.join(ROOT, "build", "scenes", "roster.json"), encoding="utf-8"))["heroes"]
    old_speeds = {}
    old_ground = {}
    for path, into in ((os.path.join(ROOT, "content", "data", "walk-speeds.json"), old_speeds),
                       (os.path.join(ROOT, "content", "data", "walk-ground.json"), old_ground)):
        if os.path.exists(path):
            into.update(json.load(open(path, encoding="utf-8")))
    speeds, ground, done, missing, read_by_footfalls = {}, {}, {}, set(), set()
    for h in roster:
        if only and h["key"] not in only:
            continue
        for p in h.get("poses", []):
            if p.get("pose") not in SIDE:
                continue
            key = f"{p['set']}/{p['clip']}"
            if key in done:
                continue
            clip = man.get(p["set"], {}).get(p["clip"])
            pace = p.get("pace") or []
            if not clip or not pace:
                continue
            paths = frames_of(clip)
            n = p.get("frames", clip["frames"]["count"])
            if not all(os.path.exists(x) for x in paths) or n < 36:
                done[key] = None
                missing.add(key)
                print(f"{h['key']:<22} {p['pose']:<9} {key:<44} "
                      + ("frames missing (being cut?)" if n >= 36 else f"{n} drawings, too few to read") + ": its old numbers kept")
                continue
            seconds_a_frame = frame_seconds(pace, n)
            al = [np.asarray(Image.open(x).convert("RGBA"))[..., 3] for x in paths]
            w = al[0].shape[1]
            px, note = ground_slides(al, seconds_a_frame)
            per_px = p["box"]["w"] / w  # world units (size 1) a source pixel
            if px is not None and len(px) == n:
                at = np.concatenate([[0.0], np.cumsum(px * per_px)])
                ground[key] = [round(float(v), 5) for v in at]
                done[key] = float(at[-1] / (n * seconds_a_frame))
                read_by_footfalls.add(key)
                if show:
                    print(f"{h['key']:<22} {p['pose']:<9} {key:<44} {done[key]:5.3f} units/s ({1.732 / done[key]:4.2f} s a hex), "
                          f"slide {px.min():5.1f}..{px.max():5.1f} px a frame; {note}")
                continue
            prof, w2 = strip_profiles(al)
            old = slide(prof, w2) if prof is not None else None
            done[key] = old * per_px / seconds_a_frame if old else None
            if show:
                print(f"{h['key']:<22} {p['pose']:<9} {key:<44} footfalls not read ({note}); "
                      + (f"the strip's {done[key]:5.3f} units/s" if done[key] else "no feet: the game's step"))
    # every walk pose of a unit: a side walk read by its footfalls its own; the side walks read by the strip the fastest of them (a
    # strip read short where both feet stand still reads slow, never fast); the up / down walks the side walks' mean (the same gait)
    for h in roster:
        if only and h["key"] not in only:
            continue
        poses = [p for p in h.get("poses", []) if p.get("pose") in SIDE + UPDOWN]
        keys = [f"{p['set']}/{p['clip']}" for p in poses if p["pose"] in SIDE]
        strip = [done[k] for k in keys if done.get(k) and k not in read_by_footfalls]
        own = {k: (done[k] if k in read_by_footfalls else max(strip)) for k in keys if done.get(k)}
        if not own or max(own.values()) < 0.15:
            continue
        mean = float(np.mean(list(own.values())))
        for p in poses:
            key = f"{p['set']}/{p['clip']}"
            if p["pose"] in SIDE and key in own:
                speeds[key] = round(own[key], 4)
            elif (p["pose"] in UPDOWN and key not in done) or (p["pose"] in SIDE and key not in missing):
                speeds.setdefault(key, round(mean, 4))  # a side walk with no feet to read: its unit's other side (one gait)
    # a clip whose frames are missing (being cut) or that has under 36 drawings keeps what it had, and so do the up / down walks of a
    # unit none of whose side walks was read; so does every unit not asked for
    for h in roster:
        poses = [p for p in h.get("poses", []) if p.get("pose") in SIDE + UPDOWN]
        side = [f"{p['set']}/{p['clip']}" for p in poses if p["pose"] in SIDE]
        if side and all(k in missing for k in side):
            missing.update(f"{p['set']}/{p['clip']}" for p in poses if p["pose"] in UPDOWN)
            for k in (f"{p['set']}/{p['clip']}" for p in poses if p["pose"] in UPDOWN):
                speeds.pop(k, None)
    for key in missing:
        if key in old_speeds:
            speeds[key] = old_speeds[key]
        if key in old_ground:
            ground[key] = old_ground[key]
    if only:
        asked = {f"{p['set']}/{p['clip']}" for h in roster if h["key"] in only for p in h.get("poses", [])}
        for key, v in old_speeds.items():
            if key not in asked:
                speeds.setdefault(key, v)
        for key, v in old_ground.items():
            if key not in asked:
                ground.setdefault(key, v)
    for key in list(ground):
        if key not in speeds:
            del ground[key]
    if "--dry" in sys.argv:
        print(len(speeds), "walk clips read (--dry: nothing written)")
        return
    for name, data in (("walk-speeds.json", speeds), ("walk-ground.json", ground)):
        for folder in (os.path.join(ROOT, "content", "data"), os.path.join(ROOT, "build", "scenes")):
            with open(os.path.join(folder, name), "w", encoding="utf-8") as f:
                json.dump(dict(sorted(data.items())), f, indent=1 if name == "walk-speeds.json" else None, ensure_ascii=False)
    print(len(speeds), "walk clips with their video's ground speed,", len(ground), "with it frame by frame")


if __name__ == "__main__":
    main()
