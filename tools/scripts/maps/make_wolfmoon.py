"""WOLFMOON: the wolves' test map (the user, 2026-11-29: "can you make a new test map icon called WolfMoon where I get all wolves in game in
the same map, and both Garams Wolf and Red Wolf and his WereWolf are playable characters, them you can fill the 20 enemies quota with
wolves and other monsters that you consider might need testing"; the button: "it should go under Mapa de Monstros and leave room for more
Unitz").

The party: three Garams, each pinned to one form by its spawn ("form", engine/world/Board.h MapSpawn::form): Lobisomem (werewolf), Lobo
Completo (fullWolf), Lobo Vermelho (redWolf), with that form's stats and art (content/data/hero-forms.json). They stand more than 4 hexes
apart, so the party is a split one (MapStage placeFormation: every hero keeps the map's place); the game adds the other heroes beside the
first, as on every test map. A form whose art is not cut and cooked yet is drawn with Garam's own art until it is.
The enemies: every wolf of the game (the Mordavian Puppy, Wolf and Wolf Final, the StagWolf) and the two War Dogs, then the monsters whose
art changed most recently (the newest cut-result.json of each set; the Horse left out, held until its failed check is fixed). The board:
the open plains of content/maps/ember/monstros-novos-c002.json, as the Unitz maps. Written as content/maps/ember/wolfmoon001.json, set
active, listed in the test mode's missions (place "Teste"); the test menu's "WolfMoon" button opens it.

    python -I tools/scripts/maps/make_wolfmoon.py
"""
import copy
import importlib.util
import json
import os
import time

HERE = os.path.dirname(os.path.abspath(__file__))
s = importlib.util.spec_from_file_location("mut", os.path.join(HERE, "make_unit_tests.py"))
mut = importlib.util.module_from_spec(s)
s.loader.exec_module(mut)

MID, TITLE, VERSION = "wolfmoon", "WolfMoon", 2
GARAMS = [("werewolf", 12, 44), ("fullWolf", 20, 44), ("redWolf", 28, 44)]   # 8 hexes apart: a split party, each keeps its place
# version 2 (the user, 2026-11-30: "now also add Kael and Selene as playable characters in WolfMoon, to make my tester life easier. I
# think the skeleton man is almost ready, he should be in that map too"): Kael and Selene beside the Garams, and the three of them as the
# map's guest heroes (MapDraft::guestHeroes: they fight here whoever the Party screen has); the Skeleton Warrior first of the newest
GUESTS = [("Kael", "vanguard", 36, 44), ("Selene", "conjurer", 44, 44)]
WOLVES = ["mordavianWolfFinal", "mordavianWolf", "morvenianWolf", "stagWolf", "wardog2", "wardog"]
# the monsters whose art changed most recently (2026-11-29 / 11-27, newest first), the Horse left out (held: its check failed)
NEWEST = ["skeletonWarrior", "sickRat", "birolhoLegs", "deepgroundBeetle", "ashesCrawler", "giantBeetle", "omnieye", "nekomata", "emberedVanguard", "witch",
          "boar", "stag", "sahagin", "mushroomMan", "bigBlueCalf"]
SPOTS = [(x, y) for y in (36, 30, 24, 18) for x in (8, 16, 24, 32, 40)]   # 4 rows of 5, wide apart (the big ones need room)


def write(path, text):
    """A content file another program holds for a moment fails with "Errno 22" (campaign.json at 11:47 PM, free a minute later): 12 tries, 5 s apart."""
    for attempt in range(12):
        try:
            with open(path, "w", encoding="utf-8") as f:
                f.write(text)
            return
        except OSError:
            if attempt == 11:
                raise
            time.sleep(5)


def main():
    classes = {**json.load(open(mut.EMBER, encoding="utf-8"))["classes"], **json.load(open(mut.RULES, encoding="utf-8"))["classes"]}
    enemies = [k for k in WOLVES + NEWEST if k in classes][:20]
    missing = [k for k in WOLVES + NEWEST if k not in classes]
    if missing:
        print("no class (left out):", ", ".join(missing))
    tpl = json.load(open(mut.TEMPLATE, encoding="utf-8"))
    level = tpl["draft"]["enemySpawns"][0].get("level", 15)
    hero = next((u for u in tpl["draft"]["playerSpawns"] if u.get("classId") in mut.PARTY), {})
    names = [classes[k].get("name", k) for k in enemies]
    briefing = ("Os lobos do jogo e as formas de lobo do Garam. Três Garams jogáveis, cada um numa forma: Lobisomem, Lobo Completo e "
                "Lobo Vermelho; Kael e Selene com eles. Contra: " + ", ".join(names) + ".")
    objective = "Ver as formas de lobo do Garam e cada lobo andar, atacar, levar dano e cair"
    m = copy.deepcopy(tpl)
    d = m["draft"]
    m["serial"], m["savedAt"] = VERSION, int(time.time() * 1000)
    d.update(id=MID, title=TITLE, briefing=briefing, objective=objective, timeOfDayManual=True, timeOfDay="day", ambientIntensity=2.2,
             sunIntensity=4.0)
    d["playerSpawns"] = [{**{k: v for k, v in hero.items() if k not in ("name", "classId", "x", "y")},
                          "name": "Garam", "classId": "moonwarden", "form": form, "x": x, "y": y} for form, x, y in GARAMS]
    d["playerSpawns"] += [{**{k: v for k, v in hero.items() if k not in ("name", "classId", "x", "y")}, "name": n, "classId": c, "x": x, "y": y}
                          for n, c, x, y in GUESTS]
    d["guestHeroes"] = ["Garam"] + [n for n, _, _, _ in GUESTS]
    d["enemySpawns"] = [{"name": n, "classId": k, "x": x, "y": y, "level": level, "useClassSprite": True}
                        for n, k, (x, y) in zip(names, enemies, SPOTS)]
    d["neutralSpawns"] = []
    path = os.path.join(mut.MAPS, f"{MID}{VERSION:03d}.json")
    open(path, "w", encoding="utf-8").write(json.dumps(m, indent=2, ensure_ascii=False) + "\n")
    active = json.loads(open(mut.ACTIVE, encoding="utf-8").read())
    active[MID] = VERSION
    write(mut.ACTIVE, json.dumps(dict(sorted(active.items())), indent=2, ensure_ascii=False) + "\n")
    camp_text = open(mut.CAMPAIGN, encoding="utf-8").read()
    camp = json.loads(camp_text)
    entry = {"id": MID, "index": 0, "title": TITLE, "place": "Teste", "briefing": briefing, "objective": objective, "win": "rout",
             "mapFile": f"{MID}000.json"}
    at = next((i for i, x in enumerate(camp["missions"]) if x.get("id") == MID), None)
    if at is None:
        camp["missions"].append(entry)
    else:
        camp["missions"][at] = entry
    compact = json.dumps(camp, ensure_ascii=False, separators=(",", ":"))
    write(mut.CAMPAIGN, compact + ("\n" if camp_text.endswith("\n") else ""))
    print(path)
    for form, x, y in GARAMS:
        print("party: Garam", form, (x, y))
    for n, c, x, y in GUESTS:
        print("party:", n, c, (x, y))
    for i, (n, k) in enumerate(zip(names, enemies), 1):
        print(i, n, k)


if __name__ == "__main__":
    main()
