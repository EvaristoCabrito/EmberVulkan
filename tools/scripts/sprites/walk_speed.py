"""How fast each walk clip's feet cover the ground, as the video plays (the user, 2026-11-26 3 AM: "they must move like in the videos
period"; "o resultado deve ser andar igual no vídeo"; "tem que tocar igual no vídeo e adaptar para menos frames nas resoluções baixas").

The walk videos are walks in place: the body stays put (video_sprite.py holds it) and the foot on the ground slides back under it at the
walking speed. Per frame pair, the shift that best lines up the bottom strip of the figure (the rows the planted foot is in; the foot in
the air is above them) is that foot's slide; the median over the loop is the clip's ground speed in pixels a frame. With the clip's own
timing (the roster's pace: the video's frame time) and its box (world units over the frame's pixels), that is world units a second at the
unit's size 1. The game moves the unit that fast and plays the clip at the video's own speed (MapStage.h feetSpeed / walkClock).

Every walk pose of every unit in the roster, the same way (side walks measured; the up / down walks, whose feet slide toward or away from
the camera, take their unit's side speed: the same gait). A clip whose strip cannot be read (no feet on the ground: fliers) is left out
and walks at the game's step with its frames at the video's speed.
Writes content/data/walk-speeds.json and build/scenes/walk-speeds.json ("set/clip": world units a second).

    python -I tools/scripts/sprites/walk_speed.py [--show]"""
import json
import os
import sys

import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
GAME = os.path.join(ROOT, "content", "assets", "game")
SIDE = ("walk", "walkLeft", "walkSide")
UPDOWN = ("walkUp", "walkDown", "walkBack", "walkFront")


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


def strip_profiles(paths, width=480):
    """Column profile of the bottom strip of each frame (alpha), all frames at one width."""
    al = []
    for p in paths:
        im = Image.open(p).convert("RGBA")
        a = np.asarray(im)[..., 3]
        al.append(a)
    h, w = al[0].shape
    rows = np.where(np.max(np.stack([x.max(axis=1) for x in al]), axis=0) > 64)[0]
    if len(rows) == 0:
        return None, w
    # the ground: the lowest row most frames touch; the strip: 3 % of the figure's height above it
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


def foot_slide(paths):
    """The planted foot followed frame to frame (the user, 2026-11-27: "o ox desliza"): in the bottom strip of each frame, the solid
    pieces touching the ground (a boot, a hoof); a piece that is still there in the next frame, both its edges moved by the same
    amount and its width kept, is a foot standing on the ground, and that shift is how far the ground slid under it. The median
    over the clip, source pixels a frame; None when fewer than a third of the frames show a planted foot (then the strip reading).
    The whole strip's shift (slide) mixes both feet, a tail, a staff's tip and the robe's hem, and read the Ox 15 % and Voss's
    right walk 55 % short: their bodies went less far than their legs stepped, and the feet slid."""
    al = [np.asarray(Image.open(x).convert("RGBA"))[..., 3] > 64 for x in paths]
    rows = [np.where(a.any(axis=1))[0] for a in al]
    if any(len(r) == 0 for r in rows):
        return None
    ground = int(np.median([r.max() for r in rows]))
    fig = ground - int(np.median([r.min() for r in rows]))
    band = max(3, int(fig * 0.025))

    def pieces(row):
        out, start = [], None
        for x, v in enumerate(row):
            if v and start is None:
                start = x
            if not v and start is not None:
                if x - start >= 6:
                    out.append((start, x - 1))
                start = None
        if start is not None:
            out.append((start, len(row) - 1))
        return out

    bl = [pieces(a[max(0, ground - band):ground + 2].any(axis=0)) for a in al]
    shifts = []
    for k in range(len(al) - 1):
        best = None
        for a0, a1 in bl[k]:
            for b0, b1 in bl[k + 1]:
                if min(a1, b1) - max(a0, b0) <= 0:
                    continue
                dl, dr = b0 - a0, b1 - a1
                if abs(dl - dr) <= 2 and abs((a1 - a0) - (b1 - b0)) <= 2:
                    if best is None or a1 - a0 > best[1]:
                        best = ((dl + dr) / 2.0, a1 - a0)
        if best is not None:
            shifts.append(best[0])
    if len(shifts) < max(4, (len(al) - 1) / 3):
        return None
    sh = np.array(shifts)
    sign = np.sign(np.median(sh)) or 1.0
    moving = np.abs(sh[np.sign(sh) == sign])
    return float(np.median(moving)) if len(moving) >= len(sh) * 0.4 else None


def main():
    show = "--show" in sys.argv
    man = {s["name"]: {c["name"]: c for c in s["clips"]} for s in
           json.load(open(os.path.join(ROOT, "build", "sprites", "battle.sprites.json"), encoding="utf-8"))["sets"]}
    roster = json.load(open(os.path.join(ROOT, "build", "scenes", "roster.json"), encoding="utf-8"))["heroes"]
    out, done, kept = {}, {}, set()
    try:
        before = json.load(open(os.path.join(ROOT, "content", "data", "walk-speeds.json"), encoding="utf-8"))
    except (OSError, ValueError):
        before = {}
    for h in roster:
        side_speed = None
        poses = [p for p in h.get("poses", []) if p.get("pose") in SIDE + UPDOWN]
        for p in sorted(poses, key=lambda p: p["pose"] not in SIDE):
            key = f"{p['set']}/{p['clip']}"
            if key in done:
                if p["pose"] in SIDE and done[key]:
                    side_speed = side_speed or done[key]
                continue
            clip = man.get(p["set"], {}).get(p["clip"])
            pace = p.get("pace") or []
            if not clip or not pace:
                continue
            n = p.get("frames", clip["frames"]["count"])
            # the time the game really holds a frame (the pace's runs): many 36-frame walks play at 24 a second and repeat 4 times
            # in the 6 s sample; read as sample / frames they came out 4 times too slow and the body crawled under the legs
            runs, run = [], 1
            for a, b in zip(pace, pace[1:]):
                if a == b:
                    run += 1
                else:
                    runs.append(run)
                    run = 1
            runs.append(run)
            seconds_a_frame = float(np.median(runs)) / 240.0
            if p["pose"] in SIDE:
                paths = frames_of(clip)
                if not all(os.path.exists(x) for x in paths):
                    # frames not on disk (a set being cut again right now): the clip keeps the speed it had
                    if key in before:
                        done[key] = before[key]
                        side_speed = side_speed or before[key]
                        kept.add(p["set"])
                    continue
                w = Image.open(paths[0]).size[0]
                px = foot_slide(paths)
                if px is None:
                    prof, w = strip_profiles(paths)
                    px = slide(prof, w) if prof is not None else None
                if px is None:
                    done[key] = None
                    if show:
                        print(f"{h['key']:<22} {p['pose']:<9} {key:<44} no feet on the ground: left out")
                    continue
                units = px * p["box"]["w"] / w / seconds_a_frame
                done[key] = units
                side_speed = side_speed or units
                out[key] = round(units, 4)
                if show:
                    print(f"{h['key']:<22} {p['pose']:<9} {key:<44} {px:6.2f} px a frame, {1 / seconds_a_frame:5.1f} fps -> "
                          f"{units:5.2f} units/s ({1.732 / units:4.2f} s a hex)")
            elif side_speed:
                out[key] = round(side_speed, 4)
                done[key] = side_speed
                if show:
                    print(f"{h['key']:<22} {p['pose']:<9} {key:<44} the side walk's {side_speed:5.2f} units/s")
    # Each side walk at its own video's speed (the user, 2026-11-27: "fazer deslocar igual OLD Neera em todo mundo": her body
    # covers exactly the ground her feet cover in each video; one speed a unit, the fastest side's, gave her right walk the left
    # video's speed, 3 times her feet). A side with no reading takes the unit's other side; the up / down walks, whose feet slide
    # toward or away from the camera, take the mean of the unit's sides (the same gait). A reading under 0.15 units/s (a still
    # strip: placeholders drawn at 1-2 fps) is left out.
    by_unit = {}
    for h in roster:
        poses = [p for p in h.get("poses", []) if p.get("pose") in SIDE + UPDOWN]
        side = {f"{p['set']}/{p['clip']}": done.get(f"{p['set']}/{p['clip']}") for p in poses if p["pose"] in SIDE}
        good = [v for v in side.values() if v and v >= 0.15]
        if not good:
            continue
        mean = sum(good) / len(good)
        for p in poses:
            k = f"{p['set']}/{p['clip']}"
            own = side.get(k) if p["pose"] in SIDE else None
            by_unit.setdefault(k, round(own if own and own >= 0.15 else mean, 4))
    out = by_unit
    for k, v in before.items():  # a set whose frames were not on disk keeps every speed it had
        if k.split("/")[0] in kept:
            out[k] = v
    for path in (os.path.join(ROOT, "content", "data", "walk-speeds.json"), os.path.join(ROOT, "build", "scenes", "walk-speeds.json")):
        json.dump(dict(sorted(out.items())), open(path, "w", encoding="utf-8"), indent=1, ensure_ascii=False)
    print(len(out), "walk clips with their video's ground speed")


if __name__ == "__main__":
    main()
