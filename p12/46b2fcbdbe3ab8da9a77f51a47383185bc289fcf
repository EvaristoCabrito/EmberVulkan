"""Centre ONE unit's walks by the torso (docs/SPRITE_STANDARD.md "Centralizar os andares pelo tronco"; the user, 2026-12-07: "poderia
salvar o processo correto de centralizar os personagens porque quase todos foram alterados globalmente e estou tendo de refazer um
por um").

    python -I tools/scripts/sprites/centre_walk_torso.py <heroKey> [--poses walk,walkLeft,walkDownLeft] [--write]

One unit per run, never a loop over units. Without --write it only measures and draws the picture; with --write it writes:
  - build/scenes/roster.json (the game reads it when it opens; no cook: the frames do not change)
  - the hero's reuse poses file when its poses come from one (Kael V4: content/data/kael-v4-poses.json), so the next apply keeps it
  - otherwise the clips go into that set's "centreTorso" list in content/sprite-overrides.json, which the apply reads every time
Every file it writes is copied aside first (*-<date>-before-centre-torso-<hero>.json).

The method (Kael's three walks, 2026-12-07): the torso = the middle of the solid figure between 15 % and 50 % of its height from the
top (head and legs out); held where the IDLE's torso stands in the game (its first frame, with the idle's own shift when the set
centres the idle), its slow drift taken off by a circular mean over 31 frames, the sway of each step kept. Never the feet frame by
frame (they open and close every step: the body shakes sideways). Prints the torso's range before / after; the picture
build/video-cut/<hero>-walks-centro.jpg shows every walk before and now on the hex's centre line: show it to the user."""
import argparse
import datetime
import json
import os
import shutil
import sys

import numpy as np
from PIL import Image, ImageDraw

ROOT = r"C:\EmberEngineB"
sys.path.insert(0, os.path.join(ROOT, "tools", "scripts", "sprites"))
import apply_sprite_overrides as aso  # noqa: E402

ROSTER = os.path.join(ROOT, "build", "scenes", "roster.json")
MANIFEST = os.path.join(ROOT, "build", "sprites", "battle.sprites.json")
OVERRIDES = os.path.join(ROOT, "content", "sprite-overrides.json")


def read(p):
    return json.load(open(p, encoding="utf-8"))


def write(p, d, indent):
    open(p + ".tmp", "w", encoding="utf-8").write(json.dumps(d, ensure_ascii=False, indent=indent) + ("\n" if indent else ""))
    os.replace(p + ".tmp", p)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("hero")
    ap.add_argument("--poses", default="")
    ap.add_argument("--write", action="store_true")
    a = ap.parse_args()
    os.chdir(ROOT)
    roster, manifest = read(ROSTER), read(MANIFEST)
    clips = {(s["name"], c["name"]): c for s in manifest["sets"] for c in s["clips"]}
    hero = next(h for h in roster["heroes"] if h["key"] == a.hero)
    want = [x for x in a.poses.split(",") if x] or [p["pose"] for p in hero["poses"] if p["pose"].startswith("walk")]

    def frames(p):
        c = clips[(p["set"], p["clip"])]["frames"]
        return c["pattern"], c["count"]

    idle = next(p for p in hero["poses"] if p["pose"] == "idle")
    ipat, _ = frames(idle)
    ip = ipat.replace("{}", "1")
    at = aso.torso_x(ip, idle["box"]["w"] / Image.open(ip).width)
    if idle.get("centerIdle") and idle.get("bodyShift"):
        at -= idle["bodyShift"][0] * idle["box"]["w"]  # the game moves the card by -bodyShift x its width
    print(f"{a.hero}: the idle's torso stands at {at:+.3f} units from the hex centre")

    new, rows = {}, []
    for p in hero["poses"]:
        if p["pose"] not in want:
            continue
        pat, n = frames(p)
        r = {"pattern": pat, "frames": n, "box": p["box"]}
        bs = aso.centre_torso(r, at)
        w = p["box"]["w"]
        upp = w / Image.open(pat.replace("{}", "1")).width
        t = np.array([aso.torso_x(pat.replace("{}", str(i)), upp) for i in range(1, n + 1)])
        old = np.array(p.get("bodyShift") or [0.0] * n) * w
        now = np.array(bs) * w
        print(f"  {p['pose']:<14} {p['set']}/{p['clip']} {n} frames: torso {(t - old).min():+.3f}..{(t - old).max():+.3f} "
              f"-> {(t - now).min():+.3f}..{(t - now).max():+.3f}")
        new[p["pose"]] = bs
        rows.append((p["pose"], pat, w, old / w, np.array(bs)))

    idx, H, TW = list(range(0, 143, 12)), 260, 170
    strips = []
    for pose, pat, w, old, now in rows:
        n = len(now)
        for label, bs in (("antes", old), ("agora", now)):
            pick = [i for i in idx if i < n]
            row = Image.new("RGB", (TW * len(idx), H + 22), (24, 24, 30))
            d = ImageDraw.Draw(row)
            d.text((4, 2), f"{a.hero} {pose} {label}", fill="white")
            for k, i in enumerate(pick):
                im = Image.open(pat.replace("{}", str(i + 1))).convert("RGBA")
                im = im.resize((max(1, int(im.width * H / im.height)), H))
                dx = int(round(-bs[i] * w / (w / im.width)))
                layer = Image.new("RGBA", row.size, (0, 0, 0, 0))
                x = k * TW + TW // 2 - im.width // 2 + dx
                if x < 0:
                    im, x = im.crop((-x, 0, im.width, im.height)), 0
                layer.alpha_composite(im, (x, 22))
                row.paste(layer.convert("RGB"), (0, 0), layer)
                d.line([(k * TW + TW // 2, 22), (k * TW + TW // 2, H + 22)], fill=(255, 210, 0), width=1)
            strips.append(row)
    if strips:
        out = Image.new("RGB", (strips[0].width, sum(s.height + 4 for s in strips)), (255, 210, 0))
        y = 0
        for s in strips:
            out.paste(s, (0, y))
            y += s.height + 4
        pic = os.path.join(ROOT, "build", "video-cut", f"{a.hero}-walks-centro.jpg")
        out.save(pic, quality=92)
        print("picture:", pic)
    if not a.write:
        print("measured only (--write writes it)")
        return

    stamp = datetime.date.today().strftime("%Y%m%d") + f"-before-centre-torso-{a.hero}"
    over = read(OVERRIDES)
    reuse = next((ru for ru in over.get("reuse", []) if a.hero in ru.get("heroes", [])), None)
    note = "torso held where the idle stands (centre_walk_torso.py; docs/SPRITE_STANDARD.md, the user 2026-12-07)"
    targets = [ROSTER] + ([os.path.join(ROOT, reuse["poses"])] if reuse else [])
    for f in targets:
        shutil.copy2(f, f.replace(".json", f"-{stamp}.json"))
    for p in hero["poses"]:
        if p["pose"] in new:
            p["bodyShift"] = new[p["pose"]]
            p.pop("centreEachFrame", None)
            p["centreTorso"] = note
    write(ROSTER, roster, None)
    if reuse:
        pf = os.path.join(ROOT, reuse["poses"])
        d = read(pf)
        poses = d["poses"] if "poses" in d else d["hero"]["poses"]
        for p in poses:
            if p["pose"] in new:
                p["bodyShift"] = new[p["pose"]]
                p.pop("centreEachFrame", None)
                p["centreTorso"] = note
        write(pf, d, 1)
        print("written: roster +", reuse["poses"])
        return
    by_set = {}
    for p in hero["poses"]:
        if p["pose"] in new:
            by_set.setdefault(p["set"], []).append(p["clip"])
    shutil.copy2(OVERRIDES, OVERRIDES.replace(".json", f"-{stamp}.json"))
    for st in over["sets"]:
        if st.get("set") in by_set:
            st["centreTorso"] = sorted(set(st.get("centreTorso", [])) | set(by_set[st["set"]]))
            for c in by_set[st["set"]]:
                if c in st.get("centreEachFrame", []):
                    st["centreEachFrame"].remove(c)
    try:
        write(OVERRIDES, over, 1)
        print("written: roster + centreTorso in content/sprite-overrides.json", by_set)
    except OSError as e:
        print(f"roster written; content/sprite-overrides.json is locked ({e}): add \"centreTorso\": {by_set} to the set by hand")


if __name__ == "__main__":
    main()
