"""Ashen Forest Crossing 017: the road back, the map wider, secrets past the road. Built ON TOP of 016 (the version the game plays).

The user, 2026-12-07: "there used to be a road on this corner of the map, ashen forest crossing, you cant have lamps in random
places like this without a road, create a new road tileset ... make the map a big wider for the road and more interesting
secrets in case the player chooses to explore past the road deeper in the forest".

016 is only read. Everything of 016 stays as it is, moved 14 hexes east (every tile, height, tree, prop, enemy, the party, the
exit, the waypoint to Deep Ashen Forest). This pass:

  - 14 new columns of dead forest west of the giant road, so the road runs through the wood instead of along the board's edge;
  - the giant road (016's columns 0 to 8) wears the road tile set "ashen-cart-road-v01" (engine/world/GroundAssets.h
    kEmberRoadTiles; the draft's "emberRoad"): the bed in its middle, the shoulders on its two edge columns each side, the
    crossing piece where the two open bands cross it and at the brigands' toll. The road hexes are still plains;
  - five hidden places in the new wood, none of them open to the road (a faint trail starts three hexes inside the trees):
      the smugglers' cache, the crawler nest, the ash shrine, the old graves, the fallen giant; each with a chest;
  - their keepers: the map's own enemy classes, the same level as the rest.

    python -I tools/scripts/maps/make_ashen_crossing_v17.py

Only 3D pieces are placed. The script fails if the party cannot reach the exit, the waypoint, every enemy and every chest, if a
prop stands on a unit, if any piece or class is not in the game's lists, or if anything of 016 changed besides its place.
"""
import copy
import json
import os
import random
import time

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
SRC = os.path.join(ROOT, "content", "maps", "ember", "ashen-forest-crossing016.json")
OUT = os.path.join(ROOT, "content", "maps", "ember", "ashen-forest-crossing017.json")
CATALOG = os.path.join(ROOT, "content", "data", "editor-catalog.json")
EMBER = os.path.join(ROOT, "content", "ember-classes.json")
RULES = os.path.join(ROOT, "content", "data", "battle-rules.json")
SERIAL = 17
WEST = 14  # the new columns, west of 016's first

ROAD_SET = "ashen-cart-road-v01"
BED, SHOULDER, CROSSING = 80, 81, 82  # GroundAssets.h kRoadBed / kRoadShoulder / kRoadCrossing
ROAD_COLS = range(0, 9)               # 016's giant road
CROSS_ROWS = set(range(47, 51)) | set(range(76, 85))  # the two open bands across the road, the toll

CHEST = "ember-polyhaven-treasure-chest"
TREES = ["ember-bosque-morto-v02-tall-ash", "ember-bosque-morto-v02-forked-elm", "ember-bosque-morto-v02-old-oak",
         "ember-bosque-morto-v02-broken-snag", "ember-bosque-morto-v02-wide-beech", "tree-3d-dead-oak-v02", "tree-3d-dead-snag-v02",
         "ember-wisp-revisited-lightning-split-v02"]
LEVEL = 8
ROOMY = {"ashesCrawler"}  # the big ones: a free ring round them

# The hidden places, in 017's own columns: (name, centre, clearing radius, the hex its trail runs to, props, chest, keepers).
# A prop is (id, dx, dy, blocks); the chest is (dx, dy, tier); a keeper is (class, name, dx, dy).
SECRETS = [
    ("the smugglers' cache", (6, 104), 2, (10, 107),
     [("ember-fire-v02-campfire", 0, 0, False), ("ember-props-crate-v02", -1, -1, True), ("ember-props-crate-v02", -2, 0, True),
      ("ember-props-barrel-v02", 1, -2, True), ("ember-props-sacks-v02", -1, 1, True), ("ember-treasure-weapon-rack-v02", 1, 2, True)],
     (2, -1, "better"), []),
    ("the old graves", (4, 85), 2, (9, 87),
     [("ember-mausoleum-family-stele", -1, -1, True), ("ember-mausoleum-family-stele", 0, -1, True),
      ("ember-mausoleum-family-stele", 1, -1, True), ("ember-polyhaven-rusted-spade", 1, 1, False),
      ("ember-fire-v02-hand-lantern", -1, 1, False)],
     (0, 1, "better"),
     [("emberedZombie", "Restless Dead", -2, 0), ("emberedZombie", "Restless Dead", 2, 0)]),
    ("the crawler nest", (5, 62), 3, (10, 65),
     [("ember-dungeon-bone-pile", -3, 0, False), ("ember-dungeon-bone-pile", 2, 1, False), ("ember-dungeon-bone-pile", -1, 2, False),
      ("ember-dungeon-bone-pile", 1, -3, False), ("rocks-3d-grey-outcrop", -3, 1, True)],
     (0, 0, "best"),
     [("ashesCrawler", "Nest Crawler", -1, -2), ("ashesCrawler", "Nest Crawler", 2, -1), ("screechingBat", "Nest Bat", -2, 2),
      ("screechingBat", "Nest Bat", 1, 2)]),
    ("the fallen giant", (8, 43), 2, (11, 45),
     [("ember-wisp-revisited-giant-dead-oak-v02", -1, -1, True), ("ember-wisp-revisited-uprooted-leaning-v03", 1, -1, True),
      ("ember-wisp-revisited-root-arch-v02", 0, 1, True), ("ember-wisp-revisited-broken-stump", -2, 1, True)],
     (0, 0, "base"), []),
    ("the ash shrine", (6, 24), 2, (10, 27),
     [("ember-mosteiro-saint-statue", 0, -2, True), ("ember-fire-v02-candle-shrine", 0, -1, False),
      ("ember-fire-v02-candle-menhir", -2, 0, False), ("ember-fire-v02-candle-menhir", 2, 0, False),
      ("ember-mausoleum-stone-urn", -1, -2, True), ("ember-mausoleum-stone-urn", 1, -2, True)],
     (0, 0, "best"),
     [("witch", "Shrine Keeper", 0, 2), ("emberedZombie", "Ash Pilgrim", -1, 1), ("emberedZombie", "Ash Pilgrim", 1, 1)]),
]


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


def line(a, b, cols, rows):
    """The hexes of a walk from a to b, each step the neighbour nearest to b."""
    out, cur = [a], a
    while cur != b:
        cur = min(neighbors(*cur, cols, rows), key=lambda n: (hexdist(n, b), n))
        out.append(cur)
    return out


def main():
    doc0 = json.load(open(SRC, encoding="utf-8"))
    d0 = doc0["draft"]
    cat = json.load(open(CATALOG, encoding="utf-8"))
    decs, info = cat["decorations"], cat["editor"]["decorationInfo"]
    classes = {**json.load(open(EMBER, encoding="utf-8"))["classes"], **json.load(open(RULES, encoding="utf-8"))["classes"]}
    C0, R = d0["cols"], d0["rows"]
    C = C0 + WEST
    rng = random.Random(20261207)
    d = copy.deepcopy(d0)
    d["cols"] = C

    # --- 016, moved east: the grids ------------------------------------------------------------------------------------------------
    def widen(key, fill):
        old = d0[key]
        out = []
        for r in range(R):
            out.extend([fill] * WEST)
            out.extend(old[r * C0:(r + 1) * C0])
        return out

    tiles = widen("tiles", "woods")
    variants = widen("tileVariants", 0)
    rots = widen("tileRots", 0)
    elev = widen("terrainElevations", 0)

    def at(c, r):
        return r * C + c

    # --- the road: 016's giant road wears the road set -----------------------------------------------------------------------------
    road = {"bed": 0, "shoulder": 0, "crossing": 0}
    for r in range(R):
        for c0 in ROAD_COLS:
            i = at(c0 + WEST, r)
            if tiles[i] != "plains":
                continue
            edge = c0 < 2 or c0 > 6
            piece = SHOULDER if edge else CROSSING if r in CROSS_ROWS else BED
            variants[i] = piece
            road["shoulder" if piece == SHOULDER else "crossing" if piece == CROSSING else "bed"] += 1

    # --- 016, moved east: everything standing on it --------------------------------------------------------------------------------
    for deco in d["decorations"]:
        deco["x"] += WEST
    for kind in ("playerSpawns", "enemySpawns", "neutralSpawns"):
        for u in d[kind]:
            u["x"] += WEST
    for fx in d.get("elementalFx", []):
        if "x" in fx:
            fx["x"] += WEST

    def footprint(deco):
        fp = (decs.get(deco["id"]) or {}).get("footprint") or [{"dx": 0, "dy": 0}]
        return [(deco["x"] + f["dx"], deco["y"] + f["dy"]) for f in fp]

    def blocks(deco):
        if "blocksPath" in deco:
            return bool(deco["blocksPath"])
        return bool((info.get(deco["id"]) or {}).get("blocksByDefault"))

    taken = {}
    for deco in d["decorations"]:
        for cell in footprint(deco):
            taken[cell] = deco["id"]
    for kind in ("playerSpawns", "enemySpawns", "neutralSpawns"):
        for u in d[kind]:
            taken[(u["x"], u["y"])] = "unit"

    added, enemies, chests = [], [], []
    open_new = set()  # the new wood's clearings and trails: no tree stands there

    def put(pid, cell, **extra):
        if not (0 <= cell[0] < C and 0 <= cell[1] < R) or cell in taken:
            raise SystemExit(f"{pid} at {cell}: the hex is taken by {taken.get(cell)} or off the map")
        deco = {"id": pid, "x": cell[0], "y": cell[1]}
        deco.update(extra)
        for c in footprint(deco):
            if c in taken and c != cell:
                raise SystemExit(f"{pid} at {cell}: its hex {c} is taken by {taken[c]}")
            taken[c] = pid
        added.append(deco)

    # --- the hidden places ---------------------------------------------------------------------------------------------------------
    for name, centre, radius, trail_end, props, chest, keepers in SECRETS:
        if centre[0] + radius >= WEST - 2 or trail_end[0] > WEST - 3:
            raise SystemExit(f"{name}: it would show from the road")
        clearing = ring(centre, radius, C, R)
        trail = line(centre, trail_end, C, R)
        for cell in clearing + trail:
            tiles[at(*cell)] = "plains"
            open_new.add(cell)
        for pid, dx, dy, blocking in props:
            extra = {"blocksPath": True} if blocking else {}
            put(pid, (centre[0] + dx, centre[1] + dy), **extra)
        cx, cy, tier = chest
        put(CHEST, (centre[0] + cx, centre[1] + cy), chestTier=tier)
        chests.append((centre[0] + cx, centre[1] + cy))
        for cls, uname, dx, dy in keepers:
            cell = (centre[0] + dx, centre[1] + dy)
            if cell in taken:
                raise SystemExit(f"{uname} at {cell}: the hex is taken by {taken[cell]}")
            taken[cell] = "unit"
            enemies.append({"x": cell[0], "y": cell[1], "classId": cls, "name": uname, "level": LEVEL})

    # --- the new wood's trees: never in a clearing or on a trail, never against the road's shoulder, apart from each other --------
    tree_cells = []
    cells = [(c, r) for r in range(R) for c in range(0, WEST - 1)]
    rng.shuffle(cells)
    for cell in cells:
        if cell in taken or cell in open_new:
            continue
        if any(n in open_new for n in neighbors(*cell, C, R)):
            continue
        if any(abs(t[0] - cell[0]) <= 3 and abs(t[1] - cell[1]) <= 3 and hexdist(cell, t) < 3 for t in tree_cells):
            continue
        put(rng.choice(TREES), cell, blocksPath=True)
        tree_cells.append(cell)

    d["tiles"], d["tileVariants"], d["tileRots"], d["terrainElevations"] = tiles, variants, rots, elev
    d["decorations"] = d["decorations"] + added
    d["enemySpawns"] = d["enemySpawns"] + enemies
    d["emberRoad"] = ROAD_SET

    # --- checks --------------------------------------------------------------------------------------------------------------------
    unknown = sorted({x["id"] for x in d["decorations"] if x["id"] not in decs})
    if unknown:
        raise SystemExit(f"not in the editor catalog: {unknown}")
    flat = sorted({x["id"] for x in added if not decs[x["id"]].get("model3d")})
    if flat:
        raise SystemExit(f"not 3D: {flat}")
    bad_class = sorted({e["classId"] for e in enemies if e["classId"] not in classes})
    if bad_class:
        raise SystemExit(f"not a class: {bad_class}")
    for key, n in (("tiles", C * R), ("tileVariants", C * R), ("tileRots", C * R), ("terrainElevations", C * R)):
        if len(d[key]) != n:
            raise SystemExit(f"{key}: {len(d[key])} cells for a {C} x {R} map")
    # 016 untouched but for its place
    for r in range(R):
        for c0 in range(C0):
            i0, i1 = r * C0 + c0, at(c0 + WEST, r)
            if d0["tiles"][i0] != tiles[i1] or d0["terrainElevations"][i0] != elev[i1] or d0["tileRots"][i0] != rots[i1]:
                raise SystemExit(f"016's hex {(c0, r)} changed")
            if d0["tileVariants"][i0] != variants[i1] and not (c0 in ROAD_COLS and tiles[i1] == "plains"):
                raise SystemExit(f"016's hex {(c0, r)} changed its tile version off the road")
    moved = [dict(x, x=x["x"] - WEST) for x in d["decorations"][:len(d0["decorations"])]]
    if moved != d0["decorations"]:
        raise SystemExit("016's decorations changed")
    for kind in ("playerSpawns", "neutralSpawns"):
        if [dict(u, x=u["x"] - WEST) for u in d[kind]] != d0[kind]:
            raise SystemExit(f"016's {kind} changed")
    if [dict(u, x=u["x"] - WEST) for u in d["enemySpawns"][:len(d0["enemySpawns"])]] != d0["enemySpawns"]:
        raise SystemExit("016's enemies changed")

    blocked = set()
    for deco in d["decorations"]:
        if blocks(deco):
            blocked.update(footprint(deco))
    props = {}
    for deco in added:
        for cell in footprint(deco):
            props[cell] = deco["id"]
    units = set()
    for kind in ("playerSpawns", "enemySpawns", "neutralSpawns"):
        for u in d[kind]:
            cell = (u["x"], u["y"])
            if cell in blocked or cell in props:
                raise SystemExit(f"{u['name']} at {cell} stands on {props.get(cell, 'a blocking prop')}")
            if kind != "playerSpawns":
                if cell in units:
                    raise SystemExit(f"two units at {cell}")
                units.add(cell)
    # the big ones keep a free ring round them, as in 016
    for e in enemies:
        if e["classId"] in ROOMY:
            for n in neighbors(e["x"], e["y"], C, R):
                if n in taken:
                    raise SystemExit(f"{e['name']} at {(e['x'], e['y'])}: {taken[n]} stands beside it at {n}")
    tile = {(i % C, i // C): t for i, t in enumerate(tiles)}
    walk = {k for k, t in tile.items() if t != "void" and k not in blocked}
    party = [(u["x"], u["y"]) for u in d["playerSpawns"]]
    seen, todo = {party[0]}, [party[0]]
    while todo:
        cur = todo.pop()
        for nb in neighbors(*cur, C, R):
            if nb in walk and nb not in seen:
                seen.add(nb)
                todo.append(nb)

    def reachable_beside(cell):
        return cell in seen or any(n in seen for n in neighbors(*cell, C, R))

    exit_deco = next(x for x in d["decorations"] if x["id"] == "dungeon-exit")
    waypoint = next(x for x in d["decorations"] if x["id"] == "floor-connector")
    must = {"exit": (exit_deco["x"], exit_deco["y"]), "waypoint": (waypoint["x"], waypoint["y"])}
    for e in d["enemySpawns"]:
        must[f"{e['name']} {(e['x'], e['y'])}"] = (e["x"], e["y"])
    for x in d["decorations"]:
        if "treasure-chest" in x["id"]:
            must[f"chest {(x['x'], x['y'])}"] = (x["x"], x["y"])
    lost = [k for k, cell in must.items() if not reachable_beside(cell)]
    if lost:
        raise SystemExit(f"cut off from the party: {lost}")
    # a hidden place is hidden: no open hex of the new wood within two hexes of the road's west shoulder
    for cell in open_new:
        if cell[0] >= WEST - 2:
            raise SystemExit(f"the open hex {cell} shows from the road")

    doc = {"serial": SERIAL, "savedAt": int(time.time() * 1000), "draft": d}
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write(json.dumps(doc, ensure_ascii=False, indent=2))
    kinds = {}
    for x in added:
        kinds[x["id"]] = kinds.get(x["id"], 0) + 1
    foes = {}
    for e in enemies:
        foes[e["classId"]] = foes.get(e["classId"], 0) + 1
    print(f"{os.path.basename(OUT)}: {C0} x {R} -> {C} x {R}; road hexes {road}; {len(SECRETS)} hidden places, {len(chests)} chests at {chests}; "
          f"{len(tree_cells)} new trees; enemies {len(d0['enemySpawns'])} -> {len(d['enemySpawns'])} (new: {foes}); "
          f"{len(seen)} of {len(walk)} walkable hexes reached; all {len(must)} required places reachable")
    print(json.dumps(kinds, ensure_ascii=False))


if __name__ == "__main__":
    main()
