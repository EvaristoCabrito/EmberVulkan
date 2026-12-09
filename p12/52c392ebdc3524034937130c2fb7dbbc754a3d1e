"""Ashen Forest Crossing 018: a map that makes sense. Built ON TOP of 017 (only read).

The user, 2026-12-07, looking at 017's drawing: "esse meio inteiro que merda e essa", "eu nao quero essa merda eu pedi para
fazer um mapa que tenha sentido". The middle of 017 (rows 48 to 79) was the first Crossing map (88 x 32, versions 001 to 003)
left whole inside the bigger one since 004: trees on a grid, a zigzag trail to an east exit that no longer exists, a strip of
hill. And the waypoint and the exit stood in the north-east corner, away from the lamp-lit road.
Then, on the first 018 drawing (exit and waypoint together at the road's north end): "DOIS WAYPOINTES NO MEMSO LUGAR", and he
wrote MEIO on the east edge at half height; asked about a road to it: "SEM ESTRADA E A PORRA DA FLORESTA".

This pass:

  - the old map in the middle is gone: its trail, its hill strip, its grid of trees, the signposts along the trail. That
    stretch is the same dead forest as the rest of the map, with clearings of its own shape;
  - the stone road runs unbroken from the south edge to the north edge (the bits of the old map inside it are road now);
  - what stood in the middle stays, each in a clearing of its own: the brigands' toll camp beside the road, the camp deep in
    the wood (lookout, chest, six keepers), the crawlers' den in the east;
  - the road leads somewhere: the map's exit stands alone at the road's north end;
  - the waypoint to Deep Ashen Forest is in the forest, with NO road to it and NO unit by it ("EU NAO DISSE NO MEIO DE
    UNIDADE"): alone in a clearing on the east edge at half height (where he wrote MEIO). The player finds it by leaving
    the road;
  - the north-east corner keeps everything else it had: its lookout, chest, bones, braziers and the four wardens;
  - no monster by the exit, by the waypoint or on top of the party;
  - the monsters are spread ("OS MONSTROS PRECISAM SER MAIS ESPALHADOS", "ESSE LANCE DE SO GRUPINHOS NAO ROLA"): every enemy
    of the road and of the east wood stands alone or two together, hexes apart from the next; only the hidden places of the
    west wood keep their keepers as 017 has them;
  - the wood is not empty ("80% DO MAPA NAO TEM NADA NAO SERVE PARA NADA") and not every clearing holds something ("TODAS AS
    CLAREIRAS COM ALGO TBM NAO FAZ SENTIDO NENHUM"): about half of the east clearings get a place (a camp, a lookout, a
    stone circle, a shrine, a ruin, a nest ...), the others stay bare; more places hide among the trees with no clearing at
    all; rocks, logs, stumps and bones lie scattered through the wood; wanderers fill the stretches that had nobody;
  - every lantern post of the road has its lantern over the road (the user: "COMO VOCE PODE ... COLOCAR LAMPADAS QUE NAO
    ESTEJAM VIRADAS PARA O CENTRO DA ESTRADA"). The model's lantern hangs towards +x (east) at rot 0 and a 3D piece turns by
    rotY = -rot * 90 degrees (SceneBuilder.cpp), so a post east of the road wants rot 2;
  - the briefing and the objective say that.

    python -I tools/scripts/maps/make_ashen_crossing_v18.py

Only 3D pieces are placed. The script fails if the party cannot reach the exit, the waypoint, every enemy and every chest, if a
prop stands on a unit, if any piece is not in the game's lists, or if anything outside this pass changed.
"""
import copy
import json
import os
import random
import time

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
SRC = os.path.join(ROOT, "content", "maps", "ember", "ashen-forest-crossing017.json")
OUT = os.path.join(ROOT, "content", "maps", "ember", "ashen-forest-crossing018.json")
CATALOG = os.path.join(ROOT, "content", "data", "editor-catalog.json")
EMBER = os.path.join(ROOT, "content", "ember-classes.json")
RULES = os.path.join(ROOT, "content", "data", "battle-rules.json")
SERIAL = 18
LEVEL = 8

BED, SHOULDER, CROSSING = 80, 81, 82  # GroundAssets.h kRoadBed / kRoadShoulder / kRoadCrossing
ROAD = range(14, 23)                  # the stone road's columns (bed 16 to 20, a shoulder of two each side)
OLD_ROWS = range(48, 80)              # the first Crossing map, left in the middle
TOLL_ROWS = range(76, 85)             # the brigands' toll: the road's crossing piece
ROOMY = {"ashesCrawler"}              # the big ones: a free ring round them

TREES = ["ember-bosque-morto-v02-tall-ash", "ember-bosque-morto-v02-forked-elm", "ember-bosque-morto-v02-old-oak",
         "ember-bosque-morto-v02-broken-snag", "ember-bosque-morto-v02-wide-beech", "tree-3d-dead-oak-v02", "tree-3d-dead-snag-v02",
         "ember-wisp-revisited-lightning-split-v02"]
LANTERN = "ember-fire-v02-lantern-post-wood"
ROAD_MIDDLE = 18  # the bed's middle column
SIGNPOST = "wilds-weathered-signpost"
KEEP_SIGNPOST = (22, 70)  # the one on the road, before the toll

# The clearings of the middle stretch: (name, [(centre, radius), ...], lone tree in the middle).
CLEARINGS = [
    ("the toll camp", [((25, 73), 3), ((27, 77), 3), ((31, 76), 2)], False),
    ("the camp in the wood", [((57, 63), 5), ((53, 61), 3), ((50, 61), 2)], False),
    ("the crawlers' den", [((88, 58), 4), ((90, 56), 2)], False),
    ("a clearing", [((39, 56), 4), ((42, 58), 3)], True),
    ("a clearing", [((72, 70), 5), ((75, 67), 3), ((69, 72), 3)], True),
    ("a clearing", [((73, 53), 3), ((75, 54), 2)], True),
    ("a clearing", [((42, 72), 3), ((44, 71), 2)], True),
    ("the passage", [((99, 64), 3)], False),
]

# The exit alone at the road's north end; the waypoint alone in the forest, on the east edge at half height. No unit is moved.
# ("EU DISSE NO CANTO DO MAPA NO MEIO": against the east border, at half the map's height, row 64 of 128.)
WAYPOINT, EXIT = (100, 64), (18, 1)
# No monster by the exit either ("QUE COISA ... BOTAR MONSTROS NA SAIDA DESIGN MEDIOCRE"): the group that stood on the road's last
# stretch (rows 17 to 19) goes to the clearing east of the road, further south.
WARDENS = {}
BRAZIERS = {}
QUIET = 10        # no unit within this many hexes of the waypoint
QUIET_EXIT = 20   # nor within this many of the exit
QUIET_PARTY = 14  # nor of the party's first hex
CHEST = "ember-polyhaven-treasure-chest"

# Where 017's enemies of the road and the east wood go, by name, in the order they are listed: a target hex and the ground they
# want ("road" = the bed, "open" = a clearing, None = anywhere). POOL = a wanderer, placed where the wood has nobody.
POOL = "pool"
SPREAD = {
    "Toll Captain": [((18, 79), "road")],
    "Toll Rider": [((16, 75), "road"), ((20, 71), "road"), ((18, 66), "road")],
    "Cinder Witch": [((25, 78), "open")],
    "Embered Wanderer": [((17, 88), None), ((20, 94), None), ((15, 100), None)],
    "Ash Crawler": [((27, 90), "open")],
    "Ash Road Rider": [((17, 105), "road"), ((19, 112), "road")],
    "Cinder Bat": [((25, 107), None), ((24, 116), None)],
    "Charred Wanderer": [((17, 27), None)],
    "Pale Ash Wanderer": [((20, 36), None)],
    "North Ash Crawler": [((28, 41), "open")],
    "North Ash Bat": [((25, 31), None)],
    "Crossing Vanguard": [((58, 63), "open"), POOL],
    "Keeper of the Trail": [((54, 63), "open")],
    "Keeper of Cinders": [POOL],
    "Cinder Wanderer": [POOL, POOL],
    "Ashwood Crawler": [((88, 58), "open"), POOL, POOL],
    "Ashwood Bat": [((90, 55), "open"), POOL],
    "Warden of the Passage": [((94, 9), None)],
    "Deep Ash Witch": [((91, 9), None)],
    "Deep Ash Wanderer": [POOL],
    "Ash-Covered Wanderer": [POOL],
}
# A place: (name, props, chest, guards). A prop is (id, dx, dy, blocks); the chest is (dx, dy, tier) or None; a guard is
# (class, name, dx, dy). Offsets are from the place's middle; each piece lands on the nearest free hex of the right ground.
IN_CLEARINGS = [
    ("a brigands' camp", [("ember-fire-v02-campfire", 0, 0, False), ("ember-props-crate-v02", -2, -1, True),
                          ("ember-props-barrel-v02", -2, 0, True), ("ember-props-sacks-v02", 2, -1, True),
                          ("ember-treasure-weapon-rack-v02", 2, 1, True)], (0, -2, "better"),
     [("baseCrossbowman", "Brigand Crossbow", -3, 2), ("banditHorseman", "Brigand Rider", 3, -2)]),
    ("a stone circle", [("ember-dungeon-altar", 0, 0, True), ("ember-fire-v02-candle-menhir", 0, -3, False),
                        ("ember-fire-v02-candle-menhir", 3, -1, False), ("ember-fire-v02-candle-menhir", 3, 2, False),
                        ("ember-fire-v02-candle-menhir", 0, 3, False), ("ember-fire-v02-candle-menhir", -3, 2, False),
                        ("ember-fire-v02-candle-menhir", -3, -1, False)], (1, 1, "best"),
     [("witch", "Circle Witch", -1, -2), ("emberedVanguard", "Circle Guard", 2, 4)]),
    ("a lookout post", [("ember-ashen-lookout", 0, 0, True), ("ember-fire-v02-torch-stand", -2, 1, False),
                        ("ember-fire-v02-torch-stand", 2, 1, False), ("ember-props-crate-v02", 1, -2, True)], None,
     [("baseCrossbowman", "Lookout Crossbow", 0, 3)]),
    ("a wayside shrine", [("ember-mosteiro-saint-statue", 0, -1, True), ("ember-fire-v02-candle-shrine", 0, 0, False),
                          ("ember-fire-v02-incense-burner", -2, 0, False), ("ember-fire-v02-incense-burner", 2, 0, False),
                          ("ember-mausoleum-stone-urn", -1, -2, True), ("ember-mausoleum-stone-urn", 1, -2, True)],
     (0, 2, "better"), [("witch", "Shrine Witch", -3, 1)]),
    ("a ruin", [("ember-dungeon-pillar-v02", -2, -1, True), ("ember-dungeon-pillar-v02", 2, -1, True),
                ("ember-dungeon-pillar-v02", -2, 2, True), ("rocks-3d-grey-outcrop", 2, 2, True),
                ("ember-mausoleum-stone-urn", 0, -2, True)], (0, 0, "better"),
     [("emberedWraith", "Ruin Wraith", 0, 3), ("emberedZombie", "Ruin Dead", -4, 0)]),
    ("a crawlers' nest", [("ember-dungeon-bone-pile", -2, 0, False), ("ember-dungeon-bone-pile", 1, -2, False),
                          ("ember-dungeon-bone-pile", 2, 2, False), ("rocks-3d-grey-outcrop", -1, 3, True)], (0, 0, "base"),
     [("ashesCrawler", "Nest Crawler", 4, -1), ("screechingBat", "Nest Bat", -4, 2)]),
    ("a cage camp", [("ember-dungeon-iron-cage", -1, -1, True), ("ember-dungeon-iron-cage", 1, -1, True),
                     ("ember-fire-v02-campfire-cauldron", 0, 1, False), ("ember-dungeon-bone-pile", 2, 1, False),
                     ("ember-fire-v02-torch-stand", -3, 0, False)], (0, -2, "base"),
     [("emberedVanguard", "Cage Keeper", 3, 3)]),
    ("a woodcutters' pile", [("ember-sketchfab-pine-log", -1, 0, True), ("ember-sketchfab-pine-log-001", 1, 0, True),
                             ("ember-sketchfab-pine-log-002", 0, -1, True), ("ember-sketchfab-old-tree-stump", 2, 2, True),
                             ("ember-farmhouse-tool-rack", -2, 2, True)], None, [("emberedZombie", "Lost Woodcutter", 0, 3)]),
]
IN_THE_TREES = [
    ("graves among the trees", [("ember-mausoleum-family-stele", -1, 0, True), ("ember-mausoleum-family-stele", 0, 0, True),
                                ("ember-mausoleum-family-stele", 1, 0, True), ("ember-fire-v02-hand-lantern", 0, 1, False)],
     (2, 1, "base"), [("emberedWraith", "Grave Wraith", -2, 2)]),
    ("a fallen giant", [("ember-wisp-revisited-giant-dead-oak-v02", 0, 0, True), ("ember-wisp-revisited-uprooted-leaning-v03", 2, 0, True),
                        ("ember-wisp-revisited-root-arch-v02", -2, 1, True)], None, [("giantSpider", "Ashwood Spider", 1, 3)]),
    ("a boulder field", [("ember-polyhaven-boulder-01", 0, 0, True), ("rocks-3d-grey-outcrop", 2, 1, True),
                         ("rocks-3d-grey-outcrop", -2, 1, True), ("ember-polyhaven-boulder-01", 1, -2, True)], None,
     [("ashesCrawler", "Rock Crawler", -1, 4)]),
    ("a bone heap", [("ember-dungeon-bone-pile", 0, 0, False), ("ember-dungeon-bone-pile", 1, 1, False),
                     ("ember-dungeon-bone-pile", -1, 1, False), ("ember-dungeon-bone-pile", 0, -1, False)], (2, -1, "base"),
     [("screechingBat", "Bone Bat", -2, -2), ("screechingBat", "Bone Bat", 3, 2)]),
    ("candles in the wood", [("ember-fire-v02-candle-menhir", 0, 0, False), ("ember-fire-v02-candle-menhir", 2, -1, False),
                             ("ember-fire-v02-candle-menhir", -2, 1, False), ("ember-fire-v02-incense-burner", 0, 2, False)], None,
     [("witch", "Candle Witch", 1, -3)]),
    ("a lost cargo", [("ember-props-crate-v02", 0, 0, True), ("ember-props-crate-v02", 1, 0, True), ("ember-props-barrel-v02", -1, 1, True),
                      ("ember-props-sacks-v02", 0, -1, True)], (1, 1, "better"), [("emberedZombie", "Dead Carrier", -2, -2)]),
]
SCATTER = ["rocks-3d-grey-outcrop", "ember-polyhaven-boulder-01", "ember-sketchfab-pine-log", "ember-sketchfab-old-tree-stump",
           "ember-wisp-revisited-broken-stump", "ember-dungeon-bone-pile", "ember-sketchfab-pine-log-002"]
SCATTERED = 40
WANDERERS = [("emberedZombie", "Ash Wanderer"), ("screechingBat", "Ashwood Bat"), ("ashesCrawler", "Ashwood Crawler"),
             ("emberedZombie", "Charred Wanderer"), ("giantSpider", "Ashwood Spider"), ("emberedWraith", "Cinder Wraith")]
BLOCK = (16, 16)  # the wood east of the road, cut in blocks this size: none is left without an enemy

OBJECTIVE = ("Follow the stone road north, past the brigands' toll, to leave the forest, or leave the road and find the waypoint "
             "to Deep Ashen Forest.")
BRIEFING = ("A lamp-lit stone road runs north through Ashen Forest. Brigands have barred it with stakes and a toll gate, and their "
            "riders watch from lookouts among the trunks. Embered dead and ash crawlers roam the woodland on both sides, and "
            "the forest keeps its own secrets for those who leave the road. No road leads to the waypoint to Deep Ashen Forest: "
            "it lies deep in the eastern wood, for those who search.")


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


def is_tree(pid):
    return "tree" in pid or "bosque-morto" in pid or "wisp-revisited" in pid


def main():
    d0 = json.load(open(SRC, encoding="utf-8"))["draft"]
    cat = json.load(open(CATALOG, encoding="utf-8"))
    decs, info = cat["decorations"], cat["editor"]["decorationInfo"]
    classes = {**json.load(open(EMBER, encoding="utf-8"))["classes"], **json.load(open(RULES, encoding="utf-8"))["classes"]}
    C, R = d0["cols"], d0["rows"]
    rng = random.Random(20261218)
    d = copy.deepcopy(d0)
    tiles, variants, rots, elev = d["tiles"], d["tileVariants"], d["tileRots"], d["terrainElevations"]

    def at(c, r):
        return r * C + c

    def in_old(cell):
        return cell[1] in OLD_ROWS and cell[0] >= ROAD[0]

    def footprint(deco):
        fp = (decs.get(deco["id"]) or {}).get("footprint") or [{"dx": 0, "dy": 0}]
        return [(deco["x"] + f["dx"], deco["y"] + f["dy"]) for f in fp]

    def blocks(deco):
        if "blocksPath" in deco:
            return bool(deco["blocksPath"])
        return bool((info.get(deco["id"]) or {}).get("blocksByDefault"))

    # --- the old map's ground goes: the road whole, the rest forest ----------------------------------------------------------------
    for r in OLD_ROWS:
        for c in range(ROAD[0], C):
            i = at(c, r)
            elev[i], rots[i] = 0, 0
            if c in ROAD:
                tiles[i] = "plains"
            else:
                tiles[i], variants[i] = "woods", 0
    road = {"bed": 0, "shoulder": 0, "crossing": 0}
    for r in range(R):
        for c in ROAD:
            i = at(c, r)
            if tiles[i] != "plains":
                raise SystemExit(f"the road hex {(c, r)} is {tiles[i]}")
            edge = c < ROAD[0] + 2 or c > ROAD[-1] - 2
            variants[i] = SHOULDER if edge else CROSSING if r in TOLL_ROWS else BED
            road["shoulder" if edge else "crossing" if r in TOLL_ROWS else "bed"] += 1

    # --- the old map's trees and trail signposts go ---------------------------------------------------------------------------------
    removed = {"trees": 0, "signposts": 0}
    kept = []
    for deco in d["decorations"]:
        cell = (deco["x"], deco["y"])
        if in_old(cell) and is_tree(deco["id"]):
            removed["trees"] += 1
        elif deco["id"] == SIGNPOST and cell != KEEP_SIGNPOST:
            removed["signposts"] += 1
        else:
            kept.append(deco)
    d["decorations"] = kept

    # --- the exit to the road's north end; the waypoint, the wardens and the braziers to the passage in the eastern wood -----------
    moved = []
    for deco in d["decorations"]:
        cell = (deco["x"], deco["y"])
        if deco["id"] == "floor-connector":
            deco["x"], deco["y"] = WAYPOINT
            moved.append(("waypoint", cell, WAYPOINT))
        elif deco["id"] == "dungeon-exit":
            deco["x"], deco["y"] = EXIT
            moved.append(("exit", cell, EXIT))
        elif deco["id"] == "ember-fire-v02-brazier-tripod" and cell in BRAZIERS:
            deco["x"], deco["y"] = BRAZIERS[cell]
            moved.append(("brazier", cell, BRAZIERS[cell]))
    for e in d["enemySpawns"]:
        cell = (e["x"], e["y"])
        if cell in WARDENS:
            e["x"], e["y"] = WARDENS[cell]
            moved.append((e["name"], cell, WARDENS[cell]))
    if len(moved) != 2 + len(BRAZIERS) + len(WARDENS):
        raise SystemExit(f"the north end: only {moved} found")

    # --- the road's lantern posts: the lantern over the road -----------------------------------------------------------------------
    lanterns = 0
    for deco in d["decorations"]:
        if deco["id"] == LANTERN:
            if not 0 < abs(deco["x"] - ROAD_MIDDLE) <= 6:
                raise SystemExit(f"the lantern post at {(deco['x'], deco['y'])} is not beside the road")
            deco["rot"] = 2 if deco["x"] > ROAD_MIDDLE else 0
            lanterns += 1

    taken = {}
    for deco in d["decorations"]:
        for cell in footprint(deco):
            if cell in taken:
                raise SystemExit(f"{deco['id']} at {cell}: the hex is taken by {taken[cell]}")
            taken[cell] = deco["id"]
    for kind in ("playerSpawns", "enemySpawns", "neutralSpawns"):
        for u in d[kind]:
            cell = (u["x"], u["y"])
            if taken.get(cell, "unit") != "unit" or (cell in taken and kind != "playerSpawns"):  # 017's party shares hexes
                raise SystemExit(f"{u['name']} at {cell}: the hex is taken by {taken[cell]}")
            taken[cell] = "unit"

    # --- the middle stretch's clearings --------------------------------------------------------------------------------------------
    open_new, lone = set(), []
    for name, blobs, tree in CLEARINGS:
        for centre, radius in blobs:
            for cell in ring(centre, radius, C, R):
                if cell[0] in ROAD or cell[0] < ROAD[0]:
                    continue
                if not in_old(cell) and (tiles[at(*cell)] != "plains" and any(
                        is_tree(x["id"]) and hexdist((x["x"], x["y"]), cell) <= 1 for x in d["decorations"])):
                    continue  # outside the old map a standing tree keeps its hex
                tiles[at(*cell)] = "plains"
                open_new.add(cell)
        if tree:
            lone.append(blobs[0][0])
    # The clearings of the rest of the map that ran into the old map were cut straight along its first and last row: each gets a
    # rounded end inside the middle stretch (its run of open hexes narrowing row by row); a one-row leftover goes back to forest.
    stubs = set()
    for edge, step in ((OLD_ROWS[0] - 1, 1), (OLD_ROWS[-1] + 1, -1)):
        c = ROAD[-1] + 1
        while c < C:
            if tiles[at(c, edge)] != "plains":
                c += 1
                continue
            a = c
            while c < C and tiles[at(c, edge)] == "plains":
                c += 1
            b = c - 1
            if all(tiles[at(x, edge - step)] != "plains" for x in range(a, b + 1)):  # a leftover one row deep
                for x in range(a, b + 1):
                    tiles[at(x, edge)] = "woods"
                    stubs.add((x, edge))
                continue
            row, shrink = edge + step, 1
            while a + shrink <= b - shrink and row in OLD_ROWS:
                a, b = a + shrink, b - shrink
                for x in range(a, b + 1):
                    tiles[at(x, row)] = "plains"
                    open_new.add((x, row))
                row, shrink = row + step, 2
    added = []

    reserved = set()  # the free ring round a big one: nothing is put there
    # every hex under a piece that is not a tree: no two pieces of a place stand piled together ("OBJETOS TUDO EMPILHADOS NO
    # MESMO CANTO")
    prop_cells = {c for x in d["decorations"] if not is_tree(x["id"]) for c in footprint(x)}

    def put(pid, cell, **extra):
        deco = {"id": pid, "x": cell[0], "y": cell[1]}
        deco.update(extra)
        for c in footprint(deco):
            if not (0 <= c[0] < C and 0 <= c[1] < R) or c in taken or c in reserved:
                raise SystemExit(f"{pid} at {cell}: its hex {c} is taken by {taken.get(c, 'a free ring')} or off the map")
        for c in footprint(deco):
            taken[c] = pid
            if not is_tree(pid):
                prop_cells.add(c)
        added.append(deco)

    for cell in lone:  # as in the rest of the map: one tree standing in the middle of a clearing, on its own wooded hex
        tiles[at(*cell)] = "woods"
        open_new.discard(cell)
        put(rng.choice(TREES), cell, rot=round(rng.uniform(0, 6.28318), 5), blocksPath=True)

    # --- the content pass: the enemies spread, places in some clearings and among the trees, things lying in the wood --------------
    party0 = (d["playerSpawns"][0]["x"], d["playerSpawns"][0]["y"])
    east = [e for e in d["enemySpawns"] if e["x"] >= ROAD[0]]
    spots = [(e["x"], e["y"]) for e in d["enemySpawns"] if e["x"] < ROAD[0]]  # every placed enemy's hex
    for e in east:
        taken.pop((e["x"], e["y"]), None)
    new_enemies, placed_places, pool = [], [], []

    def exact(center, dist):
        return [c for c in ring(center, dist, C, R) if hexdist(center, c) == dist]

    def ground_ok(cell, ground):
        t, v = tiles[at(*cell)], variants[at(*cell)]
        if ground == "road":
            return v in (BED, CROSSING)
        if ground == "open":
            return t == "plains" and v == 0
        if ground == "trees":
            return t == "woods"
        return t in ("plains", "woods")

    def unit_ok(cell, gap, roomy, ground):
        if cell in taken or cell in reserved or not ground_ok(cell, ground):
            return False
        if hexdist(cell, EXIT) <= QUIET_EXIT or hexdist(cell, WAYPOINT) <= QUIET or hexdist(cell, party0) <= QUIET_PARTY:
            return False
        if any(abs(s[0] - cell[0]) <= gap and abs(s[1] - cell[1]) <= gap and hexdist(cell, s) < gap for s in spots):
            return False
        return not (roomy and any(n in taken or n in reserved for n in neighbors(*cell, C, R)))

    def stand(cls, target, gap, ground, reach=14):
        roomy = cls in ROOMY
        for dist in range(reach + 1):
            found = sorted(c for c in exact(target, dist) if unit_ok(c, gap, roomy, ground))
            if found:
                cell = rng.choice(found)
                taken[cell] = "unit"
                spots.append(cell)
                if roomy:
                    reserved.update(neighbors(*cell, C, R))
                return cell
        return None

    seen_names = {}
    for e in east:  # 017's own, each to its target
        k = seen_names.get(e["name"], 0)
        seen_names[e["name"]] = k + 1
        want = SPREAD[e["name"]][k]
        if want == POOL:
            pool.append(e)
            continue
        cell = stand(e["classId"], want[0], 3, want[1])
        if cell is None:
            raise SystemExit(f"{e['name']}: no hex near {want[0]}")
        e["x"], e["y"] = cell

    def piece_ok(pid, cell, ground, gap=1):
        deco = {"id": pid, "x": cell[0], "y": cell[1]}
        return all(0 <= c[0] < C and 0 <= c[1] < R and c not in taken and c not in reserved and ground_ok(c, ground)
                   and hexdist(c, WAYPOINT) > 4 and not any(n in prop_cells for n in ring(c, gap - 1, C, R))
                   for c in footprint(deco))

    def lay(pid, target, ground, reach=9, gap=3, **extra):
        for g in range(gap, 0, -1):  # the wanted gap first; a tighter one only where the ground leaves no other hex
            for dist in range(reach + 1):
                found = sorted(c for c in exact(target, dist) if piece_ok(pid, c, ground, g))
                if found:
                    put(pid, rng.choice(found), **extra)
                    return
        raise SystemExit(f"{pid}: no free hex near {target}")

    # 017's own camps and hidden places had their pieces side by side: each piece that touches another moves to the nearest hex
    # of the same ground with a free hex all round. The toll's line of stakes and gates, the lookouts and the lantern posts stay.
    FIXED = ("barricade", "road-gate", "lookout", "lantern-post", "signpost", "floor-connector", "dungeon-exit")
    unpiled = 0
    for deco in d["decorations"]:
        own = footprint(deco)
        if is_tree(deco["id"]) or len(own) != 1 or any(k in deco["id"] for k in FIXED):
            continue
        cell = own[0]
        if not any(n in prop_cells for n in neighbors(*cell, C, R)):
            continue
        ground = "trees" if tiles[at(*cell)] == "woods" else "open"
        del taken[cell]
        prop_cells.discard(cell)
        spot = next((c for dist in range(1, 7) for c in sorted(exact(cell, dist)) if piece_ok(deco["id"], c, ground, 2)), cell)
        deco["x"], deco["y"] = spot
        taken[spot] = deco["id"]
        prop_cells.add(spot)
        unpiled += spot != cell

    def build(place, middle, ground):
        name, props, chest, guards = place
        for pid, dx, dy, blocking in props:  # spread over the place: twice the drawn offsets, three hexes between pieces
            lay(pid, (middle[0] + 2 * dx, middle[1] + 2 * dy), ground, **({"blocksPath": True} if blocking else {}))
        if chest:
            lay(CHEST, (middle[0] + 2 * chest[0], middle[1] + 2 * chest[1]), ground, chestTier=chest[2])
        for cls, uname, dx, dy in guards:
            cell = stand(cls, (middle[0] + 2 * dx, middle[1] + 2 * dy), 4, None, 8)
            if cell:
                new_enemies.append({"x": cell[0], "y": cell[1], "classId": cls, "name": uname, "level": LEVEL})
        placed_places.append((name, middle))

    # the east wood's clearings, each one whole
    comp_of, comps = {}, []
    for r in range(R):
        for c in range(ROAD[-1] + 1, C):
            if (c, r) in comp_of or tiles[at(c, r)] != "plains" or variants[at(c, r)]:
                continue
            cells_, todo_ = [], [(c, r)]
            comp_of[(c, r)] = len(comps)
            while todo_:
                cur = todo_.pop()
                cells_.append(cur)
                for nb in neighbors(*cur, C, R):
                    if nb[0] > ROAD[-1] and nb not in comp_of and tiles[at(*nb)] == "plains" and not variants[at(*nb)]:
                        comp_of[nb] = len(comps)
                        todo_.append(nb)
            comps.append(cells_)
    busy_hexes = {c for x in d["decorations"] if not is_tree(x["id"]) for c in footprint(x)} | set(spots) | {WAYPOINT}
    bare = []
    for cells_ in comps:
        if len(cells_) < 40 or any(c in busy_hexes for c in cells_) or any(hexdist(c, party0) <= QUIET_PARTY for c in cells_):
            continue
        mx, my = sum(c[0] for c in cells_) / len(cells_), sum(c[1] for c in cells_) / len(cells_)
        bare.append(min((c for c in cells_ if c not in taken), key=lambda c: ((c[0] - mx) ** 2 + (c[1] - my) ** 2, c)))
    # Drawn by lot ("RANDOMIZE THIS SHIT"): which bare clearings get a place, how many of them, and which place goes where.
    bare.sort()
    rng.shuffle(bare)
    in_clearings, in_the_trees = list(IN_CLEARINGS), list(IN_THE_TREES)
    rng.shuffle(in_clearings)
    rng.shuffle(in_the_trees)
    drawn = rng.randint(3, min(len(in_clearings), len(bare) - 2))
    for place, middle in zip(in_clearings[:drawn], bare):
        build(place, middle, "open")
    clearing_count = (len([c for c in comps if len(c) >= 40]), len(bare), drawn)
    # places among the trees: far from every clearing, from the road and from each other
    open_all = [c for c, t in ((( i % C, i // C), t) for i, t in enumerate(tiles)) if t == "plains"]
    sites = []
    hidden = len(in_the_trees)  # all of them: the wood was empty
    tries = [(c, r) for r in range(6, R - 6) for c in range(ROAD[-1] + 8, C - 4)]
    rng.shuffle(tries)
    for cell in tries:
        if len(sites) == hidden:
            break
        if tiles[at(*cell)] != "woods" or hexdist(cell, WAYPOINT) <= QUIET or hexdist(cell, EXIT) <= QUIET_EXIT:
            continue
        if any(abs(o[0] - cell[0]) <= 6 and abs(o[1] - cell[1]) <= 6 and hexdist(cell, o) <= 5 for o in open_all):
            continue
        if any(hexdist(cell, o) < 24 for o in sites) or any(hexdist(cell, m) < 12 for _, m in placed_places):
            continue
        sites.append(cell)
    for place, middle in zip(in_the_trees, sites):
        build(place, middle, "trees")
    # things lying in the wood, both sides of the road
    lying = []
    tries = [(c, r) for r in range(2, R - 2) for c in range(1, C - 1) if c < ROAD[0] - 2 or c > ROAD[-1] + 2]
    rng.shuffle(tries)
    for cell in tries:
        if len(lying) == SCATTERED:
            break
        pid = SCATTER[len(lying) % len(SCATTER)]
        if not piece_ok(pid, cell, "trees") or any(n in taken for n in neighbors(*cell, C, R)):
            continue
        if any(hexdist(cell, o) < 9 for o in lying) or any(hexdist(cell, m) < 6 for _, m in placed_places):
            continue
        put(pid, cell, rot=round(rng.uniform(0, 4), 3), **({} if "bone" in pid else {"blocksPath": True}))
        lying.append(cell)
    # wanderers: no block of the east wood is left without an enemy; 017's pooled ones first, then new ones
    wander = 0
    for by in range(0, R, BLOCK[1]):
        for bx in range(ROAD[-1] + 2, C, BLOCK[0]):
            inside = lambda c: bx <= c[0] < bx + BLOCK[0] and by <= c[1] < by + BLOCK[1]
            if any(inside(s) for s in spots):
                continue
            who = pool.pop(0) if pool else None
            cls = who["classId"] if who else WANDERERS[wander % len(WANDERERS)][0]
            cells_ = [(c, r) for r in range(by, min(R, by + BLOCK[1])) for c in range(bx, min(C, bx + BLOCK[0]))]
            rng.shuffle(cells_)
            cell = next((c for c in cells_ if unit_ok(c, 6, cls in ROOMY, None)), None)
            if cell is None:
                if who:
                    pool.insert(0, who)
                continue
            taken[cell] = "unit"
            spots.append(cell)
            if cls in ROOMY:
                reserved.update(neighbors(*cell, C, R))
            if who:
                who["x"], who["y"] = cell
            else:
                new_enemies.append({"x": cell[0], "y": cell[1], "classId": cls, "name": WANDERERS[wander % len(WANDERERS)][1], "level": LEVEL})
                wander += 1
    tries = [(c, r) for r in range(R) for c in range(ROAD[-1] + 2, C)]
    rng.shuffle(tries)
    for who in pool:  # any of 017's still waiting: anywhere in the east wood, far from the others
        cell = next((c for c in tries if unit_ok(c, 8, who["classId"] in ROOMY, None)), None)
        if cell is None:
            raise SystemExit(f"{who['name']}: no hex left")
        taken[cell] = "unit"
        spots.append(cell)
        if who["classId"] in ROOMY:
            reserved.update(neighbors(*cell, C, R))
        who["x"], who["y"] = cell
    d["enemySpawns"] = d["enemySpawns"] + new_enemies

    # --- the middle stretch's trees: as thick as the rest of the east wood, never in or against a clearing, off the road -----------
    outside = [x for x in d0["decorations"] if is_tree(x["id"]) and x["x"] > ROAD[-1] and x["y"] not in OLD_ROWS]
    woods_outside = sum(1 for i, t in enumerate(d0["tiles"]) if t == "woods" and i % C > ROAD[-1] and i // C not in OLD_ROWS)
    cells = [(c, r) for r in OLD_ROWS for c in range(ROAD[-1] + 3, C) if tiles[at(c, r)] == "woods" and (c, r) not in lone]
    target = round(len(cells) * len(outside) / woods_outside)
    rng.shuffle(cells)
    tree_cells = [(x["x"], x["y"]) for x in d["decorations"] if is_tree(x["id"])] + lone
    planted = 0
    for cell in cells:
        if planted >= target:
            break
        if cell in taken or cell in reserved or any(n in open_new or n in taken for n in neighbors(*cell, C, R)):
            continue
        if any(abs(t[0] - cell[0]) <= 3 and abs(t[1] - cell[1]) <= 3 and hexdist(cell, t) < 3 for t in tree_cells):
            continue
        put(rng.choice(TREES), cell, rot=round(rng.uniform(0, 6.28318), 5), blocksPath=True)
        tree_cells.append(cell)
        planted += 1
    d["decorations"] = d["decorations"] + added
    d["objective"], d["briefing"] = OBJECTIVE, BRIEFING

    # --- checks --------------------------------------------------------------------------------------------------------------------
    unknown = sorted({x["id"] for x in d["decorations"] if x["id"] not in decs})
    if unknown:
        raise SystemExit(f"not in the editor catalog: {unknown}")
    flat = sorted({x["id"] for x in added if not decs[x["id"]].get("model3d")})
    if flat:
        raise SystemExit(f"not 3D: {flat}")
    for key in ("tiles", "tileVariants", "tileRots", "terrainElevations"):
        if len(d[key]) != C * R:
            raise SystemExit(f"{key}: {len(d[key])} cells for a {C} x {R} map")
    if any(t in ("ruins", "hill") for t in tiles):
        raise SystemExit("a hex of the old trail or its hill is still there")
    # outside this pass nothing changed: the ground off the old rows (but the clearings' rims) and everything standing
    for i in range(C * R):
        cell = (i % C, i // C)
        if in_old(cell) or cell in open_new or cell in stubs:
            continue
        if d0["tiles"][i] != tiles[i] or d0["terrainElevations"][i] != elev[i] or d0["tileRots"][i] != rots[i]:
            raise SystemExit(f"017's hex {cell} changed")
        if d0["tileVariants"][i] != variants[i] and cell[0] not in ROAD:
            raise SystemExit(f"017's hex {cell} changed its tile version")
    new_places = set(WARDENS.values()) | set(BRAZIERS.values()) | {WAYPOINT, EXIT}
    def bare(x):
        return json.dumps({k: v for k, v in x.items() if not (k == "rot" and x["id"] == LANTERN)}, sort_keys=True)

    before = sorted(bare(x) for x in d0["decorations"]
                    if not (in_old((x["x"], x["y"])) and is_tree(x["id"])) and x["id"] != SIGNPOST
                    and x["id"] not in ("floor-connector", "dungeon-exit") and (x["x"], x["y"]) not in BRAZIERS)
    after = sorted(bare(x) for x in d["decorations"]
                   if x not in added and x["id"] != SIGNPOST and x["id"] not in ("floor-connector", "dungeon-exit")
                   and (x["x"], x["y"]) not in BRAZIERS.values())
    ids = lambda rows: sorted(json.loads(x)["id"] for x in rows)
    if ids(before) != ids(after):
        raise SystemExit("a piece outside this pass was lost or added")
    touching = sum(1 for x in d["decorations"] if not is_tree(x["id"]) and len(footprint(x)) == 1
                   and not any(k in x["id"] for k in FIXED)
                   and any(n in prop_cells for n in neighbors(x["x"], x["y"], C, R)))
    if d["playerSpawns"] != d0["playerSpawns"]:
        raise SystemExit("the party changed")
    who = lambda e: (e["classId"], e["name"], e["level"])
    for a, b in zip(d0["enemySpawns"], d["enemySpawns"]):  # 017's enemies: all still there, the west ones where they were
        if who(a) != who(b) or (a["x"] < ROAD[0] and a != b):
            raise SystemExit(f"{a['name']} changed")
    bad_class = sorted({e["classId"] for e in d["enemySpawns"] if e["classId"] not in classes})
    if bad_class:
        raise SystemExit(f"not a class: {bad_class}")

    blocked = set()
    for deco in d["decorations"]:
        if blocks(deco):
            blocked.update(footprint(deco))
    units = set()
    for kind in ("playerSpawns", "enemySpawns", "neutralSpawns"):
        for u in d[kind]:
            cell = (u["x"], u["y"])
            if cell in blocked:
                raise SystemExit(f"{u['name']} at {cell} stands on a blocking prop")
            if kind != "playerSpawns":
                if cell in units:
                    raise SystemExit(f"two units at {cell}")
                units.add(cell)
    props = {c for x in d["decorations"] for c in footprint(x)}
    for e in d["enemySpawns"]:
        if e["classId"] in ROOMY and e["x"] >= ROAD[0]:
            for n in neighbors(e["x"], e["y"], C, R):
                if n in props or n in units:
                    raise SystemExit(f"{e['name']} at {(e['x'], e['y'])}: something stands beside it at {n}")
    crowd = {}
    for e in d["enemySpawns"]:  # spread: east of the west wood nobody has more than one other enemy within three hexes
        if e["x"] >= ROAD[0]:
            near = sum(1 for o in d["enemySpawns"] if o is not e and hexdist((e["x"], e["y"]), (o["x"], o["y"])) <= 3)
            crowd[near] = crowd.get(near, 0) + 1
            if near > 1:
                raise SystemExit(f"{e['name']} at {(e['x'], e['y'])} stands in a group of {near + 1}")
    walk = {(i % C, i // C) for i, t in enumerate(tiles) if t != "void"} - blocked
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

    must = {"exit": EXIT, "waypoint": WAYPOINT}
    for e in d["enemySpawns"]:
        must[f"{e['name']} {(e['x'], e['y'])}"] = (e["x"], e["y"])
    for x in d["decorations"]:
        if "treasure-chest" in x["id"]:
            must[f"chest {(x['x'], x['y'])}"] = (x["x"], x["y"])
    lost = [k for k, cell in must.items() if not reachable_beside(cell)]
    if lost:
        raise SystemExit(f"cut off from the party: {lost}")
    for cell in (EXIT, (EXIT[0] + 1, EXIT[1])):
        if variants[at(*cell)] != BED:
            raise SystemExit(f"{cell} is not on the road's bed")
    if tiles[at(*WAYPOINT)] != "plains" or variants[at(*WAYPOINT)] != 0:
        raise SystemExit("the waypoint is not in its clearing")
    for e in d["enemySpawns"]:
        cell = (e["x"], e["y"])
        if hexdist(cell, EXIT) <= QUIET_EXIT:
            raise SystemExit(f"{e['name']} at {cell} stands {hexdist(cell, EXIT)} hexes from the exit")
        if hexdist(cell, party0) <= QUIET_PARTY:
            raise SystemExit(f"{e['name']} at {cell} stands {hexdist(cell, party0)} hexes from the party")
        if hexdist((e["x"], e["y"]), WAYPOINT) <= QUIET:
            raise SystemExit(f"{e['name']} at {(e['x'], e['y'])} stands {hexdist((e['x'], e['y']), WAYPOINT)} hexes from the waypoint")
    for dist in range(1, 60):  # no road to the waypoint: the nearest road hex is the main road, far to the west
        if any(variants[at(c, r)] in (BED, SHOULDER, CROSSING) for c, r in ring(WAYPOINT, dist, C, R)):
            if dist < 60 - 1 and WAYPOINT[0] - dist > ROAD[-1] + 1:
                raise SystemExit(f"a road hex {dist} hexes from the waypoint")
            break

    doc = {"serial": SERIAL, "savedAt": int(time.time() * 1000), "draft": d}
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write(json.dumps(doc, ensure_ascii=False, indent=2))
    print(f"{os.path.basename(OUT)}: {C} x {R}; road hexes {road}; removed {removed}; clearings {len(CLEARINGS)} "
          f"({len(open_new)} open hexes); trees planted {planted} of {target} wanted + {len(lone)} lone; moved {moved}; "
          f"lantern posts turned to the road {lanterns}; east clearings of 40 hexes or more {clearing_count[0]}, of them bare before "
          f"{clearing_count[1]}, drawn for a place {clearing_count[2]}; places among the trees {len(sites)}; places {placed_places}; things lying in the wood {len(lying)}; 017's piled pieces moved apart {unpiled}; pieces still touching another {touching}; "
          f"enemies {len(d0['enemySpawns'])} -> {len(d['enemySpawns'])} (alone / with one other within 3 hexes: {crowd}); {len(seen)} of {len(walk)} walkable hexes reached; all {len(must)} required places reachable")


if __name__ == "__main__":
    main()
