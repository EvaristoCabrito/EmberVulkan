"""Clips whose art EmberEngine replaces or adds (content/sprite-overrides.json; an entry with "add" is a clip and poses
Ember does not have, appended once), applied to the files built from Ember's:

- build/sprites/battle.sprites.json: the clip's frames point at the new art (absolute paths, so the Cooker's Ember root
  does not apply), its fps from the art's frame time;
- build/scenes/roster.json: each listed pose gets the art's size, crop, box, frame count and a pace at the art's
  own frame time (240 Hz samples, like export_heroes.ts);
- content/data/walk-strides.json and its copy beside the roster: the strides the new clip holds.

Run it after fx_sprites.py (which rewrites the manifest) and export_heroes.ts (which rewrites the heroes file), then cook
battle.pak again. Idempotent.

    python -I tools/scripts/sprites/apply_sprite_overrides.py
"""
import copy
import json
import math
import os

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))


def load(path):
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def save(path, data, indent):
    with open(path, "w", encoding="utf-8") as f:
        json.dump(data, f, indent=indent, ensure_ascii=False)
        if indent is not None:
            f.write("\n")


def apply_pingpong(over, roster):
    """"pingpong": a looping pose of a hero's own clip played back and forth (0 .. n-1 .. 1, each frame its own time, like the
    sets' pingpong poses) in place of round and round; the frame time read off its forward pace. Marked on the pose so a
    second run does nothing."""
    for pp in over.get("pingpong", []):
        for h in roster["heroes"]:
            if h.get("key") != pp["hero"]:
                continue
            for p in h["poses"]:
                if p["pose"] not in pp["poses"] or p.get("pingpong"):
                    continue
                old, n = p["pace"], p["frames"]
                # ticks a frame: the first whole cycle of the forward pace (from frame 0 until it comes back to 0)
                back_at = next((i for i in range(1, len(old)) if old[i] == 0 and old[i - 1] != 0), len(old))
                per = back_at / n
                steps = list(range(n)) + list(range(n - 2, 0, -1))
                p["pace"] = [steps[min(len(steps) - 1, math.floor(t / per))] for t in range(round(len(steps) * per))]
                p["pingpong"] = True
                print(f"{pp['hero']} {p['pose']}: back and forth, {n} frames at {per:.2f} ticks ({len(old)} -> {len(p['pace'])} ticks)")


_CENTRE_CACHE_PATH = os.path.join(ROOT, "build", "sprites", "center-cache.json")
_centre_cache = None


def body_x(path, upp):
    """Where the feet are, in world units from the card's centre (+ = right; the user, 2026-11-28: "existia um lance chamado body
    type quando o jogo era 2D, agora só conta onde estão os pés"): the solid figure (alpha > 128) with every part thinner than 0.12
    units taken off (a sword tip on the floor, a staff, a spear, tentacle tips), then the middle of what stands in its lowest 0.25
    units, from the leftmost to the rightmost foot (a horse's hooves front and back, a knight's two boots, the shell's base)."""
    import numpy as np
    from PIL import Image
    from scipy import ndimage
    im = Image.open(path)
    a = np.asarray(im.convert("RGBA"))[..., 3]
    h, w = a.shape
    s = min(1.0, 400.0 / max(h, w))
    if s < 1.0:
        a = np.asarray(Image.fromarray(a).resize((max(1, round(w * s)), max(1, round(h * s))), Image.BILINEAR))
    u = upp / s
    m = a > 128
    k = max(1, round(0.12 / u))
    body = ndimage.binary_opening(m, structure=np.ones((k, k), bool))
    if body.sum() < 0.2 * m.sum():
        body = m
    ys, xs = np.nonzero(body)
    low = ys.max()
    band = ys >= low - max(1, round(0.25 / u))
    return ((xs[band].min() + xs[band].max() + 1) / 2 - a.shape[1] / 2) * u


def centre_shift(st, clip, pose, r):
    """[first, last] world units that move the pose's feet (body_x) to the card's centre (the idle: one value, the median over its
    frames; a fall / death: its first frame's, held), or None when the frames are not on disk. Cached by the frame files' names and
    times."""
    global _centre_cache
    from PIL import Image  # noqa: E402
    pat, n = r.get("pattern"), r.get("frames", 0)
    if not pat or n < 1:
        return None
    path = lambda i: os.path.join(ROOT, pat.replace("{}", str(i)))
    if not os.path.exists(path(1)) or not os.path.exists(path(n)):
        return None
    if _centre_cache is None:
        try:
            _centre_cache = load(_CENTRE_CACHE_PATH)
        except Exception:
            _centre_cache = {}
    idle = pose == "idle"
    fall = pose.startswith(("death", "fall")) or "Fall" in pose
    key = f"feet|{pat}|{n}|{os.path.getmtime(path(1)):.0f}|{os.path.getmtime(path(n)):.0f}|{'idle' if idle else 'fall' if fall else 'pose'}"
    if key not in _centre_cache:
        upp = r["box"]["w"] / Image.open(path(1)).width
        try:
            if idle:
                import numpy as np
                at = float(np.median([body_x(path(i), upp) for i in range(1, n + 1, max(1, n // 20))]))
                v = [round(-at, 4), round(-at, 4)]
            else:
                h0 = body_x(path(1), upp)
                h1 = h0 if fall else body_x(path(n), upp)
                v = [round(-h0, 4), round(-h1, 4)]
        except Exception as e:  # an empty frame: no shift for that pose
            print(f"{st['set']}/{clip}: centre not measured ({e})")
            v = None
        if v and any(x != x for x in v):
            v = None
        _centre_cache[key] = v
        save(_CENTRE_CACHE_PATH, _centre_cache, 0)
    return _centre_cache[key]


def centre_each_frame(r):
    """The pose's bodyShift with its feet (body_x) on the card's centre in every frame, a running median of 5; None when the frames
    are not on disk."""
    import numpy as np
    from PIL import Image
    pat, n = r.get("pattern"), r.get("frames", 0)
    if not pat or n < 1:
        return None
    path = lambda i: os.path.join(ROOT, pat.replace("{}", str(i)))
    if not all(os.path.exists(path(i)) for i in (1, n)):
        return None
    upp = r["box"]["w"] / Image.open(path(1)).width
    xs = [body_x(path(i), upp) for i in range(1, n + 1)]
    sm = [float(np.median(xs[max(0, i - 2):i + 3])) for i in range(n)]
    return [round(x / r["box"]["w"], 5) for x in sm]


# APPLY_SKIP_INCOMPLETE=1 (the user, 2026-11-26: "vai fazer tudo ao mesmo tempo"): a set or clip whose frames another cut is rewriting
# right now is left as it was in the manifest and the roster instead of stopping the whole apply; its own apply puts it in afterwards.
SKIP_INCOMPLETE = os.environ.get("APPLY_SKIP_INCOMPLETE") == "1"


def apply_reversed(over, roster):
    """"reversed": a pose that is another pose of the same hero played backwards, the same art and frames (the user, 2026-11-25: "porque
    ele precisa de um fechar e não pode rodar de trás para frente quando ele abre?"): e.g. "fold" = "unfold" backwards for a unit with no
    video of its own closing. A pose of its own (cut from a video) always wins: then nothing is added. Rebuilt on every run."""
    for rv in over.get("reversed", []):
        hero = next((h for h in roster["heroes"] if h.get("key") == rv["hero"]), None)
        if hero is None:
            continue
        hero["poses"] = [p for p in hero["poses"] if not (p["pose"] == rv["pose"] and p.get("reversedOf"))]
        if any(p["pose"] == rv["pose"] for p in hero["poses"]):
            print(f"{rv['hero']} {rv['pose']}: has its own clip, not reversed")
            continue
        src = next((p for p in hero["poses"] if p["pose"] == rv["from"] and p.get("pace")), None)
        if src is None:
            continue
        p = json.loads(json.dumps(src))
        p.update(pose=rv["pose"], label=rv.get("label", rv["pose"]), pace=list(reversed(src["pace"])), reversedOf=rv["from"])
        p.pop("impact", None)
        hero["poses"].append(p)
        print(f"{rv['hero']} {rv['pose']}: {rv['from']} backwards ({len(p['pace'])} ticks)")


def apply_then(over, roster):
    """"then": the pose a one-shot pose is followed by, whole, before the idle (the engine's HeroPose::then; the user, 2026-11-25: he opens
    and closes his limbs round a skill that needs them open, e.g. the Birolho Legs' attack2 then "fold"). Its Left variant too."""
    for t in over.get("then", []):
        hero = next((h for h in roster["heroes"] if h.get("key") == t["hero"]), None)
        if hero is None:
            continue
        for p in hero["poses"]:
            if p["pose"] in (t["pose"], t["pose"] + "Left"):
                p["then"] = t["then"]
                print(f"{t['hero']} {p['pose']}: then {t['then']}")


def main():
    over = load(os.path.join(ROOT, "content", "sprite-overrides.json"))
    manifest_path = os.path.join(ROOT, "build", "sprites", "battle.sprites.json")
    roster_path = os.path.join(ROOT, "build", "scenes", "roster.json")
    manifest = load(manifest_path)
    roster = load(roster_path)
    strides_paths = [os.path.join(ROOT, "content", "data", "walk-strides.json"),
                     os.path.join(ROOT, "build", "scenes", "walk-strides.json")]
    strides = [load(p) if os.path.exists(p) else None for p in strides_paths]

    # poses a whole set below takes over (salazar-v3's walk over salazar-final's move, 2026-10-25): on a roster this script has
    # already patched they point at that set, so the old clip's override finds nothing there and has nothing to do
    by_sets = {(st["hero"], pose) for st in over.get("sets", []) if "hero" in st and not st.get("unused") for pose in st.get("poses", {})}
    for c in over["clips"]:
        pattern = os.path.join(ROOT, c["frames"]["pattern"]).replace("\\", "/")
        count = c["frames"]["count"]
        gone = next((i for i in range(1, count + 1) if not os.path.exists(pattern.replace("{}", str(i)))), None)
        if gone is not None:
            if SKIP_INCOMPLETE:
                print(f"{c['set']}/{c['clip']}: frames being rewritten right now, left as it was")
                continue
            raise SystemExit(f"missing frame {pattern.replace('{}', str(gone))}")
        fps = 1000.0 / c["frameMs"]
        hit = 0
        for s in manifest["sets"]:
            if s["name"] != c["set"]:
                continue
            for clip in s["clips"]:
                if clip["name"] == c["clip"]:
                    clip["frames"] = {"count": count, "pattern": pattern}
                    clip["fps"] = fps
                    hit += 1
            if not hit and "add" in c:  # a clip Ember does not have (EmberEngine's own art)
                s["clips"].append({"fps": fps, "frames": {"count": count, "pattern": pattern}, "mode": c["add"]["mode"],
                                   "name": c["clip"], "pack": c["add"]["pack"]})
                hit += 1
        if not hit:
            raise SystemExit(f"{c['set']}/{c['clip']}: not in {manifest_path}")
        # the pace: frame i for the art's frame time, one loop sampled at 240 Hz
        ticks = round(count * c["frameMs"] * 240 / 1000)
        pace = [min(count - 1, math.floor(t * 1000 / (240 * c["frameMs"]))) for t in range(ticks)]
        for want in c["poses"]:
            done = 0
            for h in roster["heroes"]:
                if h.get("key") != want["hero"]:
                    continue
                for p in h["poses"]:
                    if p["pose"] == want["pose"] and p["set"] == c["set"] and p["clip"] == c["clip"]:
                        p.update(box=want["box"], nat=want["nat"], crop=want["crop"], frames=count, pace=pace, doneAt=-1)
                        done += 1
                if not done and "add" in c:  # a pose Ember does not have
                    h["poses"].append({"pose": want["pose"], "label": want.get("label", want["pose"]), "set": c["set"],
                                       "clip": c["clip"], "box": want["box"], "nat": want["nat"], "crop": want["crop"],
                                       "frames": count, "pace": pace, "doneAt": -1})
                    done += 1
            if not done and (want["hero"], want["pose"]) not in by_sets:
                raise SystemExit(f"{want['hero']} {want['pose']}: not in {roster_path}")
        for table in strides:
            if table is not None and "strides" in c:
                table[f"{c['set']}/{c['clip']}"] = c["strides"]
        print(f"{c['set']}/{c['clip']} -> {c['version']}: {count} frames at {c['frameMs']} ms, {len(c['poses'])} pose(s)")

    # "sets": a whole sprite set of EmberEngine's own (cut from video by tools/scripts/sprites/video_sprite.py, its
    # cut-result.json beside the cut spec), added to the manifest (replaced on a second run) and made the hero's art for the
    # listed poses; poses the set does not list keep their old art (e.g. Voss's back pose).
    for st in over.get("sets", []):
        cut_dir = os.path.dirname(os.path.join(ROOT, st["cut"]))
        if "cinemaOf" in st and not os.path.exists(os.path.join(cut_dir, "cut-result-cine-media.json")):
            # a Cinemática copy (every frame at ~610 px; the user, 2026-11-21) whose set is not cut yet: its spec is written and cut with
            # the set's next cut (build/video-cut/redo-sonnet.py cut, cine-chain.py); until then the game draws the Média copy
            print(f"{st['set']}: not cut yet, skipped")
            continue
        if not os.path.exists(os.path.join(ROOT, st["cut"])):
            # the same as below for a unit whose cut spec is not written yet either (the Armored Lancer, in the queue)
            print(f"{st['set']}: not cut yet, skipped (waiting for its art)")
            continue
        cut_spec = load(os.path.join(ROOT, st["cut"]))
        result_path = os.path.join(cut_dir, cut_spec.get("result", "cut-result.json"))
        if not os.path.exists(result_path):
            # a unit whose data is written before its art (the user, 2026-11-27: "montar todos os dados de todas as unidades que já estão
            # em fila, deixar tudo no codigo só esperando o desenho"): skipped until its first cut writes the result
            print(f"{st['set']}: not cut yet, skipped (waiting for its art)")
            continue
        cut = load(result_path)["clips"]
        spec = {c["clip"]: c for c in cut_spec["clips"]}
        clips = []
        # ... or whose spec and result don't match yet (another cut mid-way: a clip in the result its spec no longer has, 2026-11-27)
        # a clip's normal-map twin "<clip>~n" (video_sprite.py `normalMap`, 2026-11-30) goes in with it: its clip's mode and pack
        if SKIP_INCOMPLETE and (any(name.split("~")[0] not in spec for name in cut) or any(not os.path.exists(os.path.join(ROOT, r["pattern"]).replace("{}", str(i)))
                                   for r in cut.values() for i in range(1, r["frames"] + 1))):
            print(f"{st['set']}: frames being rewritten right now (another cut), left as it was")
            continue
        for name, r in cut.items():
            pattern = os.path.join(ROOT, r["pattern"]).replace("\\", "/")
            for i in range(1, r["frames"] + 1):
                if not os.path.exists(pattern.replace("{}", str(i))):
                    raise SystemExit(f"missing frame {pattern.replace('{}', str(i))}")
            clips.append({"fps": 1000.0 / r["frameMs"], "frames": {"count": r["frames"], "pattern": pattern},
                          "mode": spec[name.split("~")[0]]["mode"], "name": name, "pack": st["packs"].get(name.split("~")[0], "combat")})
        manifest["sets"] = [s for s in manifest["sets"] if s["name"] != st["set"]] + [{"name": st["set"], "clips": clips}]
        if st.get("unused"):
            # kept in the pack, drawn by nobody (the user: nothing is thrown away), e.g. voss-veo-media after the 64-frame Média
            print(f"{st['set']} {st['version']}: {len(clips)} clips, kept, not in use")
            continue
        for key, field in (("mediumOf", "medium"), ("lightOf", "light"), ("cinemaOf", "cinema")):
            if key not in st:
                continue
            # a copy of a hero's clips: the roster keeps pointing at the hero's own set and each pose whose clip has a copy names
            # it in "medium" (Personagens: Média draws it; voss-veo-64-media, 64 frames at ~610 px), "light" (Personagens: Leve,
            # halved like every Leve; voss-veo-36-media, 36 frames) or "cinema" (Cinemática Média / Leve: every frame at ~610 px)
            of = st[key]
            hero = next((h for h in roster["heroes"] if h.get("key") == of["hero"]), None)
            if hero is None:
                raise SystemExit(f"{of['hero']}: not in {roster_path}")
            marked = []
            for p in hero["poses"]:
                if p.get("set") == of["set"] and p.get("clip") in cut:
                    p[field] = st["set"]
                    marked.append(p["pose"])
                    if field == "light" and cut[p["clip"]].get("frameStep"):
                        # cut with an integer step (every Nth frame, voss-veo-leve-passo): the game shows the clip's frame f as f / N
                        p["lightStep"] = cut[p["clip"]]["frameStep"]
                    elif field == "light":
                        p.pop("lightStep", None)
                else:
                    if st.get("preserveOtherSets") and p.get("set") != of["set"]:
                        continue  # a partial revision must not erase other poses' quality copies
                    p.pop(field, None)
                    if field == "light":
                        p.pop("lightStep", None)
            print(f"{st['set']} {st['version']}: {len(clips)} clips, the {field} copy of {of['hero']}'s {', '.join(marked)}")
        if "mediumOf" in st or "lightOf" in st or "cinemaOf" in st:
            continue
        hero = next((h for h in roster["heroes"] if h.get("key") == st["hero"]), None)
        if hero is None and "newHero" in st:
            # a unit of EmberEngine's own (the Corrosive Slime, 2026-10-22): its catalog entry made here, its poses below
            nh = st["newHero"]
            hero = {"name": nh["name"], "key": st["hero"], "group": nh.get("group", "monster"), "sprite": nh.get("sprite", st["set"]),
                    "reversed": bool(nh.get("reversed", False)), "poses": []}
            roster["heroes"].append(hero)
        if hero is None:
            raise SystemExit(f"{st['hero']}: not in {roster_path}")
        # "heroReversed": which way the unit's art faces, for a unit that already exists (newHero sets it for a new one; the user,
        # 2026-11-27: "familiar radiante is not facing the enemy when it att": its idle and attack are drawn facing left)
        if "heroReversed" in st:
            hero["reversed"] = bool(st["heroReversed"])
        if st.get("sharedZeroIdle"):
            anchor = next((p for p in hero["poses"] if p["pose"] == "idle"), None)
            if not anchor or not anchor.get("fromZero"):
                raise SystemExit(f"{st['set']}: sharedZeroIdle requires the existing configured fromZero idle")
            anchor["sharedFrameZero"] = True
            anchor["frameZeroIn"] = True
            anchor["frameZeroOut"] = True
        for pose, name in st["poses"].items():
            if name not in cut:
                # a pose written before its clip is cut (waiting for its art): the hero keeps the art it has for that pose
                print(f"{st['set']}: {pose} ({name}) not cut yet, skipped (waiting for its art)")
                continue
            r = cut[name]
            per = r["frameMs"] * 240 / 1000  # ticks a frame (10 at 24 fps)
            pace = [min(r["frames"] - 1, math.floor(t / per)) for t in range(round(r["frames"] * per))]
            if spec[name]["mode"] == "pingpong" and r["frames"] > 2:
                # back and forth (the user, 2026-10-25, the idles' jump at the loop: "try 1"): 0 .. n-1 .. 1, each frame its own
                # time, as the old pingpong poses are paced; the loop never restarts, so it never jumps
                back = list(range(r["frames"] - 2, 0, -1))
                pace += [b for b in back for _ in range(round(per))]
            fields = dict(set=st["set"], clip=name, box=r["box"], nat=r["nat"], crop=r["crop"], frames=r["frames"], pace=pace,
                          doneAt=-1)
            # Verified shared-zero endpoints are data, never inferred from a unit name.
            for field in ("sharedFrameZero", "frameZeroIn", "frameZeroOut", "frameZeroLead", "frameZeroTail"):
                if field in r:
                    fields[field] = r[field]
            if "impact" in r:
                fields["impact"] = r["impact"]
            if "release" in r:  # a bow pose's own release (video_sprite.py releaseFrame): the game's arrow leaves there
                fields["release"] = r["release"]
            p = next((p for p in hero["poses"] if p["pose"] == pose), None)
            if p is None:
                p = {"pose": pose, "label": st.get("labels", {}).get(pose, pose)}
                hero["poses"].append(p)
            for field in ("sharedFrameZero", "frameZeroIn", "frameZeroOut", "frameZeroLead", "frameZeroTail"):
                if field not in fields:
                    p.pop(field, None)
            p.pop("bodyShift", None)  # Ember's per-frame shift belonged to its own art
            p.pop("impact", None)
            p.pop("release", None)
            if pose in st.get("onMiss", []):
                fields["onMiss"] = True
            else:
                p.pop("onMiss", None)
            # the copies' marks are made again by their own entries, listed after this set (a copy no longer in use leaves none)
            p.pop("medium", None)
            p.pop("light", None)
            p.pop("lightStep", None)
            p.pop("cinema", None)
            # a clip in the "cutscene" pack (an emote; the user, 2026-11-12: "This emote will not load during combat, only during
            # cutscenes"): the pose is marked so a fight never pins it and a cutscene streams it in (MapStage requestScenePoses)
            if st["packs"].get(name) == "cutscene":
                fields["cutscene"] = True
            else:
                p.pop("cutscene", None)
            # the set's "idleFromZero" (the user, 2026-11-26: the return to frame 0 for Isolde and Neera only): its idle restarts from
            # the first frame each time the unit comes back to it
            if pose == "idle" and st.get("idleFromZero"):
                fields["fromZero"] = True
                # "idleZeroFrame" (the user, 2026-12-01, Kael): the idle's own frame zero, where it restarts instead of frame 0
                if st.get("idleZeroFrame"):
                    fields["zeroFrame"] = int(st["idleZeroFrame"])
                else:
                    p.pop("zeroFrame", None)
            else:
                p.pop("fromZero", None)
                p.pop("zeroFrame", None)
            # the set's "idleReturn" {pose: idle frame} (the user, 2026-12-02, Kael: "we can make it so different moves have a different
            # seam"): after that pose a fromZero idle comes back in at that frame (the one its last frame matches best), not its zeroFrame
            if pose in st.get("idleReturn", {}):
                fields["idleReturn"] = int(st["idleReturn"][pose])
            else:
                p.pop("idleReturn", None)
            # (2026-12-02: no per-set idle mirror switch; every unit's idle faces its nearest foe, else its last attack: MapStage)
            p.pop("noMirror", None)
            # the set's "centerIdle" (the user, 2026-11-29, Neera: "ela pula toda vez"): the game draws the idle with its centring
            # shift too, so the feet stay where every other pose puts them
            if pose == "idle" and st.get("centerIdle"):
                fields["centerIdle"] = True
            else:
                p.pop("centerIdle", None)
            # the set's "turnRate" (the user, 2026-12-01: Neera's and Salazar's turn "playing extra slow", slower than Kael's and
            # Isolde's): the speed its turnBack plays at, times the video, instead of the game's turn speed for every unit
            if pose == "turnBack" and st.get("turnRate"):
                fields["turnRate"] = float(st["turnRate"])
            else:
                p.pop("turnRate", None)
            # the set's "headShift" (docs/SPRITE_STANDARD.md, "Cabeça onde o parado tem"): {clip: [first, last]}, world units the card is
            # moved toward the art's right so the head sits where the idle has it, from the first frame to the last (in between, a
            # straight line); written as the pose's per-frame bodyShift (the game moves the card by -bodyShift x its width)
            # CENTRED ON THE HEX (the user, 2026-11-28, the Telesm and the Embered Vanguard standing between hexes: "make sure he stays
            # centered on the HEX never in middle like this", then "faz todos"; "agora só conta onde estão os pés"): every unit cut from
            # its videos stands with its feet over the middle of its hex (a two-hex unit: of its two hexes, where the game puts its
            # card) in every pose, whatever a sword, a tentacle or a wing widens the frame by; a fall starts centred. Read off the cut frames (head_shift.py's
            # measure, cached by frame file); a set with "center": false keeps its own "headShift" (relative to its idle) instead.
            hs = centre_shift(st, name, pose, r) if st.get("center", True) else st.get("headShift", {}).get(name)
            # `centreEachFrame` (a list of the set's clips; the user, 2026-12-01, Isolde's pain react: "she seems to get a bit off set
            # during her pain react"): the feet centred on the hex in EVERY frame of that clip (its feet read frame by frame, a median of
            # 5 so a lifted foot never shakes her), not only at its first and last frame with a straight line between, which left her
            # sliding sideways while she staggers
            if name in st.get("centreEachFrame", []) and st.get("center", True):
                each = centre_each_frame(r)
                if each:
                    fields["bodyShift"] = each
                    hs = None
            if hs:
                n = r["frames"]
                fields["bodyShift"] = [round(-(hs[0] + (hs[1] - hs[0]) * i / max(1, n - 1)) / r["box"]["w"], 5) for i in range(n)]
            p.update(fields)
        # "drop": poses the hero had that the new set does not replace and must not keep (Aldric's attackLeft / castLeft in the old art:
        # the new attack and cast are drawn facing right and the game mirrors them for the left, as Kael's)
        if st.get("drop"):
            hero["poses"] = [p for p in hero["poses"] if p["pose"] not in st["drop"]]
        for table in strides:
            if table is not None:
                for name, n in st.get("strides", {}).items():
                    table[f"{st['set']}/{name}"] = n
        print(f"{st['set']} {st['version']}: {len(clips)} clips, {st['hero']}'s poses {', '.join(st['poses'])}")

    # "reuse" (the user, 2026-11-18, "make the original Aldric sprites became the sprites for enemy Lancers and their prestige classes"):
    # these heroes are drawn with the poses of a file (the art stays in the pack under its own set), whatever they had; the file keeps
    # a hero's poses that its own entry in the roster no longer has once new art replaced them.
    for ru in over.get("reuse", []):
        src = load(os.path.join(ROOT, ru["poses"]))["poses"]
        for key in ru["heroes"]:
            hero = next((h for h in roster["heroes"] if h.get("key") == key), None)
            if hero is None and "newHero" in ru:
                # a hero of its own drawn with a file's poses (OldNeera, the user 2026-11-20: "leave the old sprites saved as OldNeera")
                nh = ru["newHero"]
                hero = {"name": nh["name"], "key": key, "group": nh.get("group", "hero"), "sprite": nh.get("sprite", key),
                        "reversed": bool(nh.get("reversed", False)), "poses": []}
                roster["heroes"].append(hero)
            if hero is None:
                raise SystemExit(f"reuse: {key} not in {roster_path}")
            # A reuse entry may also define a hero's identity. Refresh it even when the roster entry
            # already exists, so a changed newHero sprite cannot silently keep the previous art key.
            if "newHero" in ru:
                nh = ru["newHero"]
                hero.update(name=nh["name"], group=nh.get("group", "hero"), sprite=nh.get("sprite", key),
                            reversed=bool(nh.get("reversed", False)))
            hero["poses"] = copy.deepcopy(src)
            print(f"reuse {key}: {len(src)} poses of {ru['poses']}")

    # "frameScale" (the user, 2026-11-26: "o birolho não pode mudar de tamanho só porque colocou os braços de fora"): per frame of a
    # pose's full clip, the size it is drawn at, from content/sprites/<set>/frame-scale.json (tools/scripts/sprites/frame_scale.py,
    # measured on the cut frames). Only while its length is the pose's frame count: a set cut again drops it until it is measured again.
    for st in over.get("sets", []):
        if "hero" not in st or "mediumOf" in st or "lightOf" in st or "cinemaOf" in st:
            continue
        hero = next((h for h in roster["heroes"] if h.get("key") == st["hero"]), None)
        path = os.path.join(ROOT, "content", "sprites", st["set"], "frame-scale.json")
        scales = load(path)["clips"] if os.path.exists(path) else {}
        for p in hero["poses"] if hero else []:
            if p.get("set") != st["set"]:
                continue
            s = scales.get(p["clip"])
            if s and len(s) == p["frames"]:
                p["frameScale"] = s
            else:
                p.pop("frameScale", None)
                if s:
                    print(f"frameScale {st['hero']} {p['pose']}: {len(s)} scales for {p['frames']} frames; dropped (run frame_scale.py again)")

    # "copies" (after every set, so a medium copy's marks come along): another unit drawn with the same art at `scale` (the Large
    # Corrosive Slime: two hexes, the Small one's art twice as big); its poses are the hero's, each box (width, height, foot) scaled.
    for st in over.get("sets", []):
        for cp in st.get("copies", []):
            src = next((h for h in roster["heroes"] if h.get("key") == st["hero"]), None)
            if src is None:
                raise SystemExit(f"{st['hero']}: not in {roster_path} (copy {cp['key']})")
            dst = next((h for h in roster["heroes"] if h.get("key") == cp["key"]), None)
            if dst is None:
                dst = {"key": cp["key"]}
                roster["heroes"].append(dst)
            dst.update(name=cp["name"], group=src.get("group", "monster"), sprite=src.get("sprite"), reversed=src.get("reversed", False))
            dst["poses"] = copy.deepcopy(src["poses"])
            for p in dst["poses"]:
                p["box"] = {k: round(v * cp["scale"], 5) for k, v in p["box"].items()}
            print(f"{cp['key']}: {st['hero']}'s {len(dst['poses'])} poses at x{cp['scale']}")

    apply_pingpong(over, roster)
    apply_reversed(over, roster)
    apply_then(over, roster)

    # "speed": a pose's own clip played faster (its pace sampled `factor` times as fast, so the pose is that much shorter in
    # the fight); marked on the pose so a second run does nothing.
    for sp in over.get("speed", []):
        for h in roster["heroes"]:
            if h.get("key") != sp["hero"]:
                continue
            for p in h["poses"]:
                if p["pose"] not in sp["poses"] or p.get("speed") == sp["factor"]:
                    continue
                old = p["pace"]
                p["pace"] = [old[min(len(old) - 1, round(i * sp["factor"]))] for i in range(math.ceil(len(old) / sp["factor"]))]
                if p.get("doneAt", -1) >= 0:
                    p["doneAt"] = math.ceil(p["doneAt"] / sp["factor"])
                p["speed"] = sp["factor"]
                print(f"{sp['hero']} {p['pose']}: {sp['factor']}x as fast ({len(old)} -> {len(p['pace'])} ticks)")

    # "feet": the heroes whose art has empty rows under the feet that the box's foot line does not count (Aldric's standing poses:
    # 0.18 units of air, foot 0, so he stood off his hex; the user, 2026-10-25: "Aldric is totally off set from his hex placement").
    # Each pose's foot = the empty share under the lowest solid row (alpha > 128) over all its frames x the box's height, as the
    # video cuts' feet lines are; measured from the frames every run.
    if over.get("feet"):
        from PIL import Image
        sets = {s["name"]: {c["name"]: c for c in s["clips"]} for s in manifest["sets"]}
        public = os.path.join(ROOT, "content", "assets", "game")
        for key in over["feet"]:
            hero = next((h for h in roster["heroes"] if h.get("key") == key), None)
            if hero is None:
                raise SystemExit(f"feet: {key} not in {roster_path}")
            for p in hero["poses"]:
                c = sets.get(p["set"], {}).get(p["clip"])
                if not c:
                    raise SystemExit(f"feet: {key} {p['pose']}: {p['set']}/{p['clip']} not in {manifest_path}")
                pattern = c["frames"]["pattern"]
                if not os.path.isabs(pattern):
                    pattern = os.path.join(public, pattern)
                low = height = 0
                for i in range(1, c["frames"]["count"] + 1):
                    with Image.open(pattern.replace("{}", str(i))) as im:
                        height = im.height
                        box = im.getchannel("A").point(lambda v: 255 if v > 128 else 0).getbbox()
                    if box:
                        low = max(low, box[3])
                p["box"]["foot"] = round((height - low) / height * p["box"]["h"], 5)
            print(f"feet {key}: " + ", ".join(f"{p['pose']} {p['box']['foot']}" for p in hero["poses"]))

    save(manifest_path, manifest, 1)
    save(roster_path, roster, None)
    for p, table in zip(strides_paths, strides):
        if table is not None:
            save(p, dict(sorted(table.items())), 1)


if __name__ == "__main__":
    main()
