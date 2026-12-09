"""Cemitério dos Esquecidos: the south wall whole, no holes.

The user, 2026-12-07, on a picture of the wall by the iron gate: "bem que você poderia completar esses muros sem falhas".

The gothic wall (row 54) was laid whole on the 60-column map (make_cemetery_gothic_parapet.py) and the map was later widened to
72 columns: every sixth hex of the row was left empty (2, 8, 14, ... 68; 38 is the one beside the gate). Each empty hex of the row
between the wall's first and last piece, outside the gate's own three hexes, gets a plain wall piece ("ember-arch-gothic-wall");
the pieces join their neighbours by themselves and the run's ends at the gate keep their pilasters (Architecture.cpp
gothicGeometry). Nothing else changes.

Writes the next version: cemiterio-esquecidos015 -> cemiterio-esquecidos016 (the newest serial plays).

    python -I tools/scripts/maps/close_cemetery_wall_gaps.py
"""
import json
import os
import time

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
MAPS = os.path.join(ROOT, "content", "maps", "ember")
MAP, SRC, OUT = "cemiterio-esquecidos", 15, 16
WALL = ("ember-arch-gothic-wall", "ember-arch-gothic-pier", "ember-arch-gothic-niche")
GATE = "ember-polyhaven-large-iron-gate"  # stands on its hex and the one to each side


def main():
    out = os.path.join(MAPS, f"{MAP}{OUT:03}.json")
    if os.path.exists(out):
        raise SystemExit(f"{out} already exists")
    doc = json.load(open(os.path.join(MAPS, f"{MAP}{SRC:03}.json"), encoding="utf-8"))
    d = doc["draft"]
    decos = d["decorations"]
    rows = {x["y"] for x in decos if x["id"] in WALL}
    if len(rows) != 1:
        raise SystemExit(f"wall pieces on rows {sorted(rows)}")
    row = rows.pop()
    wall = sorted(x["x"] for x in decos if x["id"] in WALL)
    gate = {x["x"] + dx for x in decos if x["id"] == GATE and x["y"] == row for dx in (-1, 0, 1)}
    taken = {(x["x"], x["y"]) for x in decos}
    spawns = {(s["x"], s["y"]) for k in ("playerSpawns", "enemySpawns", "neutralSpawns") for s in d.get(k, [])}
    holes = [x for x in range(wall[0], wall[-1] + 1) if x not in wall and x not in gate]
    blocked = [x for x in holes if (x, row) in taken or (x, row) in spawns]
    if blocked:
        raise SystemExit(f"something already stands on the wall row at {blocked}")
    before = json.dumps(decos, sort_keys=True)
    added = [{"id": "ember-arch-gothic-wall", "x": x, "y": row, "rot": 0, "wallOrientation": "horizontal"} for x in holes]
    if json.dumps(decos, sort_keys=True) != before:
        raise SystemExit("an existing piece changed")
    d["decorations"] = decos + added
    with open(out, "w", encoding="utf-8", newline="\n") as f:
        f.write(json.dumps({"serial": OUT, "savedAt": int(time.time() * 1000), "draft": d}, ensure_ascii=False, indent=2))
    left = [x for x in range(wall[0], wall[-1] + 1) if x not in gate and x not in wall and x not in holes]
    print(f"{MAP}{OUT:03}: row {row}, wall from column {wall[0]} to {wall[-1]}, gate on {sorted(gate)}")
    print(f"  {len(holes)} holes closed with a plain wall piece: {holes}")
    print(f"  holes left: {left}")


if __name__ == "__main__":
    main()
