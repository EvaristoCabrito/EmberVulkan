"""Ashen Forest Crossing 016: the upgrade, built ON TOP of 008 (the version the game plays, with its giant road). The user,
2026-11-27: "can you do an updgrade on the ashen forest crossing ? use newer and better enemies too, you can create a few new 3D".

Kept exactly as 008 has them: the size, every tile and height (so the ground and the giant road), the party, the exit, the passage to
Deep Ashen Forest, the five chests, the signposts and every tree that still exists in the game. This pass:

  - the trees of 008 that left the game's lists (the tall burnt pines, the hollow snags, the rotted logs: 161 places that drew
    nothing) each get a piece that exists, in the same hex: the five Bosque Morto v02 trees, the dead snag v02, a broken stump;
  - the forest thickened: more dead trees deep in the woods, never beside open ground;
  - the brigands' toll on the giant road: a line of stake barricades and the new road gates with one gap to pass, their camp behind;
  - four lookouts (new 3D) over the road, the toll, the old crossing and the passage;
  - lantern posts along the giant road, camp fires and braziers where the enemies stand;
  - the enemies: the same seven groups in the same places, 32 in all, every one a unit of the new art (Alta + 64 + 36):
    Bandit Horseman, Screeching Bat, Embered Zombie, Ashes Crawler, Fire Witch, Embered Vanguard.

    python -I tools/scripts/maps/make_ashen_crossing_v16.py

A charcoal kiln and a burnt fallen trunk were made for this map and left out at the user's word, the same day ("esses dois do
meio eu nao vou querer"): no kiln yards, no trunks. Only 3D pieces are placed. The script fails if the party cannot reach the exit, the passage, every enemy and every chest, if a prop
stands on a unit, or if any piece or class is not in the game's lists. 008 is only read.
"""
import copy
import json
import os
import random
import time

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
SRC = os.path.join(ROOT, "content", "maps", "ember", "ashen-forest-crossing008.json")
OUT = os.path.join(ROOT, "content", "maps", "ember", "ashen-forest-crossing016.json")
CATALOG = os.path.join(ROOT, "content", "data", "editor-catalog.json")
EMBER = os.path.join(ROOT, "content", "ember-classes.json")
RULES = os.path.join(ROOT, "content", "data", "battle-rules.json")
SERIAL = 16

GATE, LOOKOUT = "ember-ashen-road-gate", "ember-ashen-lookout"
BARRICADE = "ember-defenses-stake-barricade"
STAND_IN = {
    "ember-wisp-revisited-tall-burnt-pine-v02": ["ember-bosque-morto-v02-tall-ash", "ember-bosque-morto-v02-forked-elm",
                                                 "ember-bosque-morto-v02-old-oak"],
    "ember-wisp-revisited-hollow-snag-v02": ["ember-bosque-morto-v02-broken-snag", "ember-bosque-morto-v02-wide-beech",
                                             "tree-3d-dead-snag-v02"],
    "ember-wisp-revisited-rotted-hollow-log-v02": ["ember-wisp-revisited-broken-stump"],
}
DEEP_TREES = ["ember-bosque-morto-v02-tall-ash", "ember-bosque-morto-v02-forked-elm", "ember-bosque-morto-v02-old-oak",
              "ember-bosque-morto-v02-broken-snag", "ember-bosque-morto-v02-wide-beech", "tree-3d-dead-oak-v02",
              "ember-wisp-revisited-lightning-split-v02"]

# the seven groups of 008, where they stood: (centre, [(class, name), ...])
GROUPS = [
    ((8, 108), [("banditHorseman", "Ash Road Rider"), ("banditHorseman", "Ash Road Rider"),
                ("screechingBat", "Cinder Bat"), ("screechingBat", "Cinder Bat")]),
    ((8, 88), [("emberedZombie", "Embered Wanderer"), ("emberedZombie", "Embered Wanderer"), ("emberedZombie", "Embered Wanderer"),
               ("ashesCrawler", "Ash Crawler")]),
    ((9, 72), [("banditHorseman", "Toll Rider"), ("banditHorseman", "Toll Rider"), ("banditHorseman", "Toll Rider"),
               ("witch", "Cinder Witch"), ("emberedVanguard", "Toll Captain")]),
    ((45, 62), [("witch", "Keeper of Cinders"), ("witch", "Keeper of the Trail"), ("emberedVanguard", "Crossing Vanguard"),
                ("emberedVanguard", "Crossing Vanguard"), ("emberedZombie", "Cinder Wanderer"), ("emberedZombie", "Cinder Wanderer")]),
    ((76, 58), [("ashesCrawler", "Ashwood Crawler"), ("ashesCrawler", "Ashwood Crawler"), ("ashesCrawler", "Ashwood Crawler"),
                ("screechingBat", "Ashwood Bat"), ("screechingBat", "Ashwood Bat")]),
    ((9, 18), [("emberedZombie", "Pale Ash Wanderer"), ("emberedZombie", "Charred Wanderer"), ("ashesCrawler", "North Ash Crawler"),
               ("screechingBat", "North Ash Bat")]),
    ((80, 9), [("emberedVanguard", "Warden of the Passage"), ("witch", "Deep Ash Witch"), ("emberedZombie", "Deep Ash Wanderer"),
               ("emberedZombie", "Ash-Covered Wanderer")]),
]
ROOMY = {"ashesCrawler"}  # the big ones: a free ring round them
LEVEL = 8

BRIEFING = ("A long, travelled cart road follows the western edge of Ashen Forest. Brigands have barred it with stakes and a toll gate, "
            "and their riders watch from lookouts among the trunks. "
            "Embered dead and ash crawlers roam the woodland to the east. The far northern woodland holds the passage to Deep Ashen "
            "Forest. The earlier crossing remains in the central stretch.")


def neighbors(c, r, cols, rows):
    odd = [(1, 0), (-1, 0), (1, -1), (0, -1), (1, 1), (0, 1)]
    even = [(1, 0), (-1, 0), (0, -1), (-1, -1), (0, 1), (-1, 1)]
    for dc, dr in (odd if r & 1 else even):
        if 0 <= c + dc < cols and 0 <= r + dr < rows:
            yield c + dc, r + dr


def cube(c, r):
    x = c - (r - (r & 1)) // 2
    return x, r, -x - r


def hexdist(a, b):
    ax, ay, az = cube(*a)
    bx, by, bz = cube(*b)
    return max(abs(ax - bx), abs(ay - by), abs(az - bz))


def ring(center, radius, cols, rows):
    out = []
    for r in range(max(0, center[1] - radius - 1), min(rows, center[1] + radius + 2)):
        for c in range(max(0, center[0] - radius - 1), min(cols, center[0] + radius + 2)):
            if hexdist(center, (c, r)) <= radius:
                out.append((c, r))
    return out


def main():
    doc0 = json.load(open(SRC, encoding="utf-8"))
    d0 = doc0["draft"]
    cat = json.load(open(CATALOG, encoding="utf-8"))
    decs, info = cat["decorations"], cat["editor"]["decorationInfo"]
    classes = {**json.load(open(EMBER, encoding="utf-8"))["classes"], **json.load(open(RULES, encoding="utf-8"))["classes"]}
    C, R = d0["cols"], d0["rows"]
    d = copy.deepcopy(d0)
    rng = random.Random(20261127)

    tile = {(i % C, i // C): t for i, t in enumerate(d["tiles"])}
    open_ground = {k for k, t in tile.items() if t in ("plains", "ruins")}

    def near_open(cell, k):
        return any(n in open_ground for n in ring(cell, k, C, R))

    def footprint(deco):
        fp = (decs.get(deco["id"]) or {}).get("footprint") or [{"dx": 0, "dy": 0}]
        return [(deco["x"] + f["dx"], deco["y"] + f["dy"]) for f in fp]

    def blocks(deco):
        if "blocksPath" in deco:
            return bool(deco["blocksPath"])
        return bool((info.get(deco["id"]) or {}).get("blocksByDefault"))

    # --- 008's trees that left the game: a tree that exists, in the same hex ----------------------------------------------------
    swapped = 0
    for deco in d["decorations"]:
        if deco["id"] in STAND_IN and deco["id"] not in decs:
            deco["id"] = rng.choice(STAND_IN[deco["id"]])
            deco["blocksPath"] = True
            swapped += 1

    taken = {}
    for deco in d["decorations"]:
        for cell in footprint(deco):
            taken[cell] = deco["id"]
    tree_cells = {(x["x"], x["y"]) for x in d["decorations"] if blocks(x)}
    party = [(u["x"], u["y"]) for u in d["playerSpawns"]]
    exit_deco = next(x for x in d["decorations"] if x["id"] == "dungeon-exit")
    connector = next(x for x in d["decorations"] if x["id"] == "floor-connector")
    landmarks = [(exit_deco["x"], exit_deco["y"]), (connector["x"], connector["y"])]
    keep_clear = set()
    for cell in party:
        keep_clear.update(ring(cell, 3, C, R))
    for cell in landmarks:
        keep_clear.update(ring(cell, 1, C, R))

    added = []

    def free(cell):
        return 0 <= cell[0] < C and 0 <= cell[1] < R and cell not in taken and cell not in keep_clear

    def put(pid, cell, **extra):
        deco = {"id": pid, "x": cell[0], "y": cell[1]}
        deco.update(extra)
        cells = footprint(deco)
        if not all(free(c) for c in cells):
            return False
        for c in cells:
            taken[c] = pid
        added.append(deco)
        return True

    def put_near(pid, cell, radius=3, ok=None, **extra):
        for k in range(0, radius + 1):
            options = [c for c in ring(cell, k, C, R) if hexdist(c, cell) == k and free(c) and (ok is None or ok(c))]
            rng.shuffle(options)
            for c in options:
                if put(pid, c, **extra):
                    return c
        raise SystemExit(f"no room for {pid} near {cell}")

    # --- the enemies: 008's seven groups, where they stood, in the new art ---------------------------------------------------
    enemies = []
    for centre, members in GROUPS:
        for cls, name in members:
            room = 1 if cls in ROOMY else 0
            done = False
            for k in range(0, 6):
                for c in sorted(ring(centre, k, C, R)):
                    if hexdist(c, centre) == k and free(c) and all(free(n) for n in ring(c, room, C, R)):
                        enemies.append({"x": c[0], "y": c[1], "classId": cls, "name": name, "level": LEVEL})
                        for n in ring(c, room, C, R):
                            taken[n] = "unit"
                        done = True
                        break
                if done:
                    break
            if not done:
                raise SystemExit(f"no room for {name} near {centre}")
    d["enemySpawns"] = enemies
    unit_cells = {(e["x"], e["y"]) for e in enemies}

    off_road = lambda c: c[0] > 8  # the giant road (columns 0 to 8) stays open
    off_paving = lambda c: tile[c] != "ruins"  # nothing stands on the old crossing's road

    # --- the toll on the giant road: stakes and gates across it, one gap, the camp behind --------------------------------------
    toll_row = 82
    for col, pid in ((0, BARRICADE), (1, BARRICADE), (2, GATE), (3, GATE), (6, GATE), (7, BARRICADE), (8, BARRICADE)):
        if not put(pid, (col, toll_row), blocksPath=True):
            raise SystemExit(f"the toll line is not free at {(col, toll_row)}")
    for col in (4, 5):
        keep_clear.add((col, toll_row))  # the gap
    put_near(LOOKOUT, (10, 81), 3, off_road, blocksPath=True)
    camp = (11, 76)
    put_near("ember-fire-v02-campfire", camp, 2, off_road)
    put_near("ember-props-crate-v02", (12, 76), 2, lambda c: off_road(c) and off_paving(c))
    put_near("ember-props-barrel-v02", (12, 77), 2, off_road)
    put_near("ember-props-sacks-v02", (10, 77), 2, off_road)
    put_near("ember-treasure-weapon-rack-v02", (13, 76), 3, off_road)
    put_near("ember-fire-v02-torch-stand", (9, 81), 2, off_road)
    put_near("ember-fire-v02-torch-stand", (9, 83), 2, off_road)

    # --- the other lookouts -----------------------------------------------------------------------------------------------------
    put_near(LOOKOUT, (10, 105), 3, off_road, blocksPath=True)   # the first one, over the party's road
    put_near(LOOKOUT, (41, 60), 6, off_paving, blocksPath=True)  # the old crossing, beside its paving
    put_near(LOOKOUT, (76, 11), 3, None, blocksPath=True)        # the passage

    # --- the old crossing's post and the passage's wardens -----------------------------------------------------------------------
    put_near("ember-fire-v02-campfire-cauldron", (43, 65), 4, off_paving)
    put_near("ember-props-crate-v02", (42, 66), 4, off_paving)
    put_near("ember-props-barrel-v02", (44, 66), 4, off_paving)
    put_near("ember-treasure-shield-stand-v02", (41, 64), 5, off_paving)
    put_near("ember-fire-v02-torch-stand", (47, 60), 5, off_paving)
    put_near("ember-fire-v02-torch-stand", (42, 61), 5, off_paving)
    put_near("ember-fire-v02-brazier-tripod", (78, 11), 2)
    put_near("ember-fire-v02-brazier-tripod", (82, 10), 2)
    put_near("ember-dungeon-bone-pile", (77, 8), 2)
    put_near("ember-dungeon-bone-pile", (82, 7), 2)
    put_near("ember-dungeon-bone-pile", (11, 19), 2, off_road)
    put_near("ember-dungeon-bone-pile", (10, 90), 2, off_road)

    # --- lantern posts along the giant road, on its wooded shoulder ---------------------------------------------------------------
    lanterns = 0
    for row in (116, 98, 64, 46, 30, 12):
        put_near("ember-fire-v02-lantern-post-wood", (9, row), 3, lambda c: c[0] in (9, 10))
        lanterns += 1

    # --- the forest thickened, deep in the woods -------------------------------------------------------------------------------------
    deep = [k for k, t in tile.items() if t == "woods" and not near_open(k, 2)]
    rng.shuffle(deep)
    new_trees = []
    for cell in deep:
        if len(new_trees) >= 90:
            break
        if not free(cell):
            continue
        if any(abs(t[0] - cell[0]) <= 3 and abs(t[1] - cell[1]) <= 3 and hexdist(cell, t) < 3 for t in tree_cells):
            continue
        if put(rng.choice(DEEP_TREES), cell, blocksPath=True):
            new_trees.append(cell)
            tree_cells.add(cell)

    d["decorations"] = d["decorations"] + added
    d["briefing"] = BRIEFING

    # --- checks ---------------------------------------------------------------------------------------------------------------------
    unknown = sorted({x["id"] for x in d["decorations"] if x["id"] not in decs})
    if unknown:
        raise SystemExit(f"not in the editor catalog: {unknown}")
    flat = sorted({x["id"] for x in added if not decs[x["id"]].get("model3d")})
    if flat:
        raise SystemExit(f"not 3D: {flat}")
    bad_class = sorted({e["classId"] for e in enemies if e["classId"] not in classes})
    if bad_class:
        raise SystemExit(f"not a class: {bad_class}")
    blocked = set()
    for deco in d["decorations"]:
        if blocks(deco):
            blocked.update(footprint(deco))
    props = {}
    for deco in added:
        for cell in footprint(deco):
            props[cell] = deco["id"]
    for kind in ("playerSpawns", "enemySpawns", "neutralSpawns"):
        for u in d[kind]:
            cell = (u["x"], u["y"])
            if cell in blocked or cell in props:
                raise SystemExit(f"{u['name']} at {cell} stands on {props.get(cell, 'a blocking prop')}")
    seen_units = set()
    for e in enemies:
        if (e["x"], e["y"]) in seen_units:
            raise SystemExit(f"two enemies at {(e['x'], e['y'])}")
        seen_units.add((e["x"], e["y"]))
    walk = {k for k, t in tile.items() if t != "void" and k not in blocked}
    seen, todo = {party[0]}, [party[0]]
    while todo:
        cur = todo.pop()
        for nb in neighbors(*cur, C, R):
            if nb in walk and nb not in seen:
                seen.add(nb)
                todo.append(nb)

    def reachable_beside(cell):
        return cell in seen or any(n in seen for n in neighbors(*cell, C, R))

    must = {"exit": landmarks[0], "passage": landmarks[1]}
    for e in enemies:
        must[f"{e['name']} {(e['x'], e['y'])}"] = (e["x"], e["y"])
    for x in d["decorations"]:
        if "treasure-chest" in x["id"]:
            must[f"chest {(x['x'], x['y'])}"] = (x["x"], x["y"])
    lost = [k for k, cell in must.items() if not reachable_beside(cell)]
    if lost:
        raise SystemExit(f"cut off from the party: {lost}")
    for key in ("cols", "rows", "tiles", "tileVariants", "tileRots", "terrainElevations", "playerSpawns", "emberTiles", "backgroundImage"):
        if d.get(key) != d0.get(key):
            raise SystemExit(f"{key} changed from 008")

    doc = {"serial": SERIAL, "savedAt": int(time.time() * 1000), "draft": d}
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write(json.dumps(doc, ensure_ascii=False, indent=2))
    kinds = {}
    for x in added:
        kinds[x["id"]] = kinds.get(x["id"], 0) + 1
    foes = {}
    for e in enemies:
        foes[e["classId"]] = foes.get(e["classId"], 0) + 1
    print(f"{os.path.basename(OUT)}: {len(d0['decorations'])} decorations of 008 kept ({swapped} of them given a tree that exists) + "
          f"{len(added)} new ({len(new_trees)} deep trees, {lanterns} lantern posts); "
          f"enemies {len(d0['enemySpawns'])} -> {len(enemies)} {foes}; {len(seen)} of {len(walk)} walkable hexes reached; "
          f"all {len(must)} required places reachable")
    print(json.dumps(kinds, ensure_ascii=False))


if __name__ == "__main__":
    main()
