"""UNITZ: the units, one by one in alphabetical order (the user, 2026-11-28: "nada de comando em massa", "vai arrumar um por um por ordem
alfabética", "criar um mapa com os 20 primeiros", "e um shortcut do lado do mapa de monstros chamado UNITZ"). The new-art units (Alta + 64
+ 36, over 36 frames; the heroes left out, one class per art) sorted by their name; the first 20 on one board (the open plains of
content/maps/ember/monstros-novos-c002.json), the party in front. Written as content/maps/ember/unitz001.json, set active, listed in the
test mode's missions (place "Teste"); the test menu's "Units" button opens it.

    python -I tools/scripts/maps/make_unitz.py        UNITZ (the first 20)
    python -I tools/scripts/maps/make_unitz.py 2      UNITZ 2 (the user, 2026-11-29: "um mapa Unitz 2, continuação do Unitz 1 com mais
                                                       20 unidades inéditas por ordem alfabética para eu poder conferir todos do jogo"):
                                                       the next 20 in alphabetical order, none of UNITZ 1's (read from its map), as
                                                       content/maps/ember/unitz2001.json, the test menu's "Units 2" button
"""
import copy
import importlib.util
import json
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
s = importlib.util.spec_from_file_location("mut", os.path.join(HERE, "make_unit_tests.py"))
mut = importlib.util.module_from_spec(s)
s.loader.exec_module(mut)

MID, TITLE, VERSION, COUNT = "unitz", "UNITZ", 1, 20
HEROES = set(mut.PARTY) | {"kael", "garam", "vespera", "isolde", "salazar", "neera", "voss", "aldric", "selene"}
# 4 rows of 5, wide apart (the big ones need room), the party at row 44
SKIP = {"kaelEarly", "corrosiveSlime36", "corrosiveSlime64"}
SPOTS = [(x, y) for y in (36, 30, 24, 18) for x in (8, 16, 24, 32, 40)]


def main():
    classes = {**json.load(open(mut.EMBER, encoding="utf-8"))["classes"], **json.load(open(mut.RULES, encoding="utf-8"))["classes"]}
    roster = {e["key"]: e for e in json.load(open(mut.ROSTER, encoding="utf-8"))["heroes"]}
    seen, units = set(), []
    for k, e in roster.items():
        if k in HEROES or k not in classes or not mut.new_set(e):
            continue
        art = e["poses"][0].get("set")
        if art in seen:
            continue
        seen.add(art)
        units.append((classes[k].get("name", k), k))
    units.sort(key=lambda u: u[0].lower())
    page = int(sys.argv[1]) if len(sys.argv) > 1 else 1
    if page > 1:
        # after UNITZ 1 (the first 20 new-art units, kept as they are), in this order, each part alphabetical: the rest of the new-art
        # units; every summon, the incomplete ones too (the user, 2026-11-29: "make sure all Summons are spread across the Unitz maps,
        # mesmo os incompletos para eles já aparecerem prontos quando ficarem"); the monsters whose art has 36 frames or more (the user,
        # same day: "nos mapas unitz eu não encontro os monstros com 36 frames como o Penitent, black cultist etc."; the Golem Ancião
        # too: "pode botar o golem"), but not Kael's old art (Guerreiro) or the Slime's own 36 / 64 copies. Page N takes the
        # next COUNT of that list that no earlier page holds (read from those maps).
        done = set()
        for p in range(1, page):
            pid = MID if p == 1 else f"{MID}{p}"
            prev = json.load(open(os.path.join(mut.MAPS, f"{pid}{VERSION:03d}.json"), encoding="utf-8"))
            done |= {u["classId"] for u in prev["draft"]["enemySpawns"]}
        summons = json.load(open(os.path.join(os.path.dirname(mut.RULES), "summons.json"), encoding="utf-8"))["classes"]
        ember = json.load(open(mut.EMBER, encoding="utf-8"))["classes"]
        names = {**classes, **summons}
        skeys = set(summons) | {k for k, v in ember.items() if isinstance(v, dict) and v.get("role") == "Invocação"}
        sumlist = sorted(((names[k].get("name", k), k) for k in skeys if k in classes), key=lambda u: u[0].lower())
        old36 = []
        for k, e in roster.items():
            if k in HEROES or k not in classes or k in SKIP or mut.new_set(e) or e.get("group") != "monster":
                continue
            idle = next((p for p in e["poses"] if p["pose"] == "idle"), e["poses"][0])
            if (idle.get("frames") or 0) >= 36:
                old36.append((classes[k].get("name", k), k))
        old36.sort(key=lambda u: u[0].lower())
        combined, seen_k = [], set(done)
        for u in units + sumlist + old36:
            if u[1] not in seen_k:
                seen_k.add(u[1])
                combined.append(u)
        units = combined
    first = units[:COUNT]
    mid = MID if page == 1 else f"{MID}{page}"
    title = TITLE if page == 1 else f"{TITLE} {page}"
    tpl = json.load(open(mut.TEMPLATE, encoding="utf-8"))
    party = [u for u in tpl["draft"]["playerSpawns"] if u["classId"] in mut.PARTY]
    level = tpl["draft"]["enemySpawns"][0].get("level", 15)
    names = ", ".join(n for n, _ in first)
    briefing = (f"As 20 primeiras unidades em ordem alfabética: {names}." if page == 1 else
                f"UNITZ {page}, as próximas {len(first)} unidades em ordem alfabética: {names}.")
    objective = "Ver cada unidade andar, atacar, levar dano e cair"
    m = copy.deepcopy(tpl)
    d = m["draft"]
    m["serial"], m["savedAt"] = VERSION, int(time.time() * 1000)
    d.update(id=mid, title=title, briefing=briefing, objective=objective, timeOfDayManual=True, timeOfDay="day", ambientIntensity=2.2, sunIntensity=4.0)
    d["playerSpawns"] = copy.deepcopy(party)
    d["enemySpawns"] = [{"name": n, "classId": k, "x": x, "y": y, "level": level, "useClassSprite": True}
                        for (n, k), (x, y) in zip(first, SPOTS)]
    d["neutralSpawns"] = []
    path = os.path.join(mut.MAPS, f"{mid}{VERSION:03d}.json")
    open(path, "w", encoding="utf-8").write(json.dumps(m, indent=2, ensure_ascii=False) + "\n")
    active = json.loads(open(mut.ACTIVE, encoding="utf-8").read())
    active[mid] = VERSION
    open(mut.ACTIVE, "w", encoding="utf-8").write(json.dumps(dict(sorted(active.items())), indent=2, ensure_ascii=False) + "\n")
    camp_text = open(mut.CAMPAIGN, encoding="utf-8").read()
    camp = json.loads(camp_text)
    entry = {"id": mid, "index": 0, "title": title, "place": "Teste", "briefing": briefing, "objective": objective, "win": "rout",
             "mapFile": f"{mid}000.json"}
    at = next((i for i, x in enumerate(camp["missions"]) if x.get("id") == mid), None)
    if at is None:
        camp["missions"].append(entry)
    else:
        camp["missions"][at] = entry
    compact = json.dumps(camp, ensure_ascii=False, separators=(",", ":"))
    open(mut.CAMPAIGN, "w", encoding="utf-8").write(compact + ("\n" if camp_text.endswith("\n") else ""))
    print(path)
    for i, (n, k) in enumerate(first, 1):
        print(i, n, k)


if __name__ == "__main__":
    main()
