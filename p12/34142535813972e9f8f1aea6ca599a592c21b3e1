"""The cemeteries' lantern posts: every lantern over the street it stands by.

The user, 2026-12-07, on a picture of Cemetery Ground Part II: "COMO VOCE PODE ... COLOCAR LAMPADAS QUE NAO ESTEJAM VIRADAS PARA
O CENTRO DA ESTRADA", "CEMITERIO 1 E 2 TEM RUAS".

Writes the next version of each map (only the lantern posts' "rot" changes):
    cemiterio-esquecidos014     -> cemiterio-esquecidos015       (Cemitério dos Esquecidos)
    cemetery-ground-part-ii003  -> cemetery-ground-part-ii004    (Cemetery Ground Part II)

    python -I tools/scripts/maps/turn_cemetery_lanterns.py

How a post is turned. The three lantern models (lantern-pillar-v02, lantern-post-wood-v02, street-lamp-v02) hang their lantern
towards +x at rot 0 (measured on the .glb files), and a 3D piece turns by rotY = -rot * 90 degrees, x' = x cos + z sin,
z' = -x sin + z cos (SceneBuilder.cpp, MapStage placeModels): a lantern that must point along (dx, dz) on the board (x east,
z south) wants rot = atan2(dz, dx) / 90 degrees. The street's centre for a post is the middle of the street hexes ("nave",
the paved streets, and "snow", the trodden paths) within the smallest radius that holds enough of them to one side; the
direction is rounded to 15 degrees (90 on Part II).
"""
import json
import math
import os
import time

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
MAPS = os.path.join(ROOT, "content", "maps", "ember")
# (map, from, to, the step the direction is rounded to: Part II's streets are a straight cross, so its posts face squarely)
JOBS = [("cemiterio-esquecidos", 14, 15, 15), ("cemetery-ground-part-ii", 3, 4, 90)]
LANTERNS = ("wilds-cemetery-lantern", "wilds-lantern-post", "lamppost")
STREET = ("nave", "snow")
SQRT3 = math.sqrt(3.0)


def world(c, r):
    return SQRT3 * (c + 0.5 * (r & 1)), 1.5 * r


def main():
    for mid, src, out, step in JOBS:
        doc = json.load(open(os.path.join(MAPS, f"{mid}{src:03}.json"), encoding="utf-8"))
        d = doc["draft"]
        C, R = d["cols"], d["rows"]
        street = [world(i % C, i // C) for i, t in enumerate(d["tiles"]) if t in STREET]
        turned, lost = [], []
        for deco in d["decorations"]:
            if deco["id"] not in LANTERNS:
                continue
            x, z = world(deco["x"], deco["y"])
            aim = None
            for radius in (2.5, 4, 6, 9, 13, 18):
                near = [(sx, sz) for sx, sz in street if (sx - x) ** 2 + (sz - z) ** 2 <= (radius * SQRT3) ** 2]
                if len(near) < 3:
                    continue
                dx, dz = sum(s[0] for s in near) / len(near) - x, sum(s[1] for s in near) / len(near) - z
                if math.hypot(dx, dz) >= 0.6 * SQRT3:  # clearly to one side
                    aim = (dx, dz)
                    break
            if aim is None:
                lost.append((deco["id"], deco["x"], deco["y"]))
                continue
            degrees = math.ceil(math.degrees(math.atan2(aim[1], aim[0])) / step - 0.5) * step
            deco["rot"] = round((degrees % 360) / 90.0, 4)
            turned.append((deco["x"], deco["y"], degrees % 360))
        before = json.load(open(os.path.join(MAPS, f"{mid}{src:03}.json"), encoding="utf-8"))["draft"]
        strip = lambda dd: json.dumps({**dd, "decorations": [{k: v for k, v in x.items() if not (k == "rot" and x["id"] in LANTERNS)}
                                                              for x in dd["decorations"]]}, sort_keys=True)
        if strip(before) != strip(d):
            raise SystemExit(f"{mid}: something besides the lantern posts' turn changed")
        with open(os.path.join(MAPS, f"{mid}{out:03}.json"), "w", encoding="utf-8", newline="\n") as f:
            f.write(json.dumps({"serial": out, "savedAt": int(time.time() * 1000), "draft": d}, ensure_ascii=False, indent=2))
        words = {0: "east", 90: "south", 180: "west", 270: "north"}
        print(f"{mid}{out:03}.json: {len(turned)} lantern posts turned, {len(lost)} with no street near {lost}")
        print("   " + ", ".join(f"({x},{y}) {words.get(a, str(a) + ' deg')}" for x, y, a in turned))


if __name__ == "__main__":
    main()
