"""Deep Ashen Forest 008: 007 with the waypoint back to Ashen Forest Crossing. The user, 2026-12-07: "the player needs to cast a
spell to return or travel back to the crossing map".

007 is only read; everything of it stays. One piece is added: a floor connector back to the Crossing at the south end of the
trail, behind where the party arrives (the party coming from the Crossing arrives beside it: MapStage arriveAtConnector).

    python -I tools/scripts/maps/make_deep_ashen_forest_v8.py
"""
import copy
import json
import os
import time

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
SRC = os.path.join(ROOT, "content", "maps", "ember", "deep-ashen-forest007.json")
OUT = os.path.join(ROOT, "content", "maps", "ember", "deep-ashen-forest008.json")
CATALOG = os.path.join(ROOT, "content", "data", "editor-catalog.json")
SERIAL = 8
BACK = (29, 47)


def main():
    doc0 = json.load(open(SRC, encoding="utf-8"))
    d = copy.deepcopy(doc0["draft"])
    decs = json.load(open(CATALOG, encoding="utf-8"))["decorations"]
    C = d["cols"]
    taken = set()
    for x in d["decorations"]:
        for f in (decs.get(x["id"]) or {}).get("footprint") or [{"dx": 0, "dy": 0}]:
            taken.add((x["x"] + f["dx"], x["y"] + f["dy"]))
    for kind in ("playerSpawns", "enemySpawns", "neutralSpawns"):
        for u in d[kind]:
            taken.add((u["x"], u["y"]))
    if BACK in taken:
        raise SystemExit(f"{BACK} is taken")
    if d["tiles"][BACK[1] * C + BACK[0]] != "plains":
        raise SystemExit(f"{BACK} is not open ground")
    if any(x["id"] == "floor-connector" and x.get("targetMapId") == "ashen-forest-crossing" for x in d["decorations"]):
        raise SystemExit("007 already has a way back to the Crossing")
    d["decorations"].append({"id": "floor-connector", "x": BACK[0], "y": BACK[1], "targetMapId": "ashen-forest-crossing", "returnConnector": True})
    if d["decorations"][:-1] != doc0["draft"]["decorations"]:
        raise SystemExit("007's decorations changed")
    doc = {"serial": SERIAL, "savedAt": int(time.time() * 1000), "draft": d}
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write(json.dumps(doc, ensure_ascii=False, indent=2))
    print(f"{os.path.basename(OUT)}: 007 + the waypoint back to the Crossing at {BACK}")


if __name__ == "__main__":
    main()
