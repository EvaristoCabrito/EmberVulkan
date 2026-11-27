"""Monster Testing 5 · Familiares: a new test map for the summons (the user, 2026-11-26: "porque não tem familiar no 4? tem 10 mil
familiares para testar"; "novos mapas, novas criaturas, chega de regravar"; "espero que tenha alguns monstros variados também"; "esse mapa
novo precisa entrar no random do link do mapa de monstros").

Every summon with new art (Alta + 64 + 36, over 36 frames: build/scenes/roster.json) on the party's side, the party in front of them, and
a few varied monsters as the enemies (one flier, a beast, a knight, a big spider, an aberration, a caster and the big troll). Monster
Testing 1-4 are not touched. The open plains board of content/maps/ember/monstros-novos-c002.json, written as
content/maps/ember/monster-testing-e001.json, set active in content/maps/active.json and listed in the test mode's Cenários
(content/data/campaign.json missions, after Monster Testing 4); the Mapa de monstro button's random list
(apps/sandbox/TestModeStage.h kMonsterTestMaps) names it too.

    python -I tools/scripts/maps/make_familiar_test.py
"""
import copy
import json
import os
import time

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
MAPS = os.path.join(ROOT, "content", "maps", "ember")
TEMPLATE = os.path.join(MAPS, "monstros-novos-c002.json")
ACTIVE = os.path.join(ROOT, "content", "maps", "active.json")
CAMPAIGN = os.path.join(ROOT, "content", "data", "campaign.json")
RULES = os.path.join(ROOT, "content", "data", "battle-rules.json")
EMBER = os.path.join(ROOT, "content", "ember-classes.json")
ROSTER = os.path.join(ROOT, "build", "scenes", "roster.json")
MID, VERSION, TITLE = "monster-testing-e", 1, "Monster Testing 5 · Familiares"
SUMMONS = ["familiar4", "zombieDog", "telesm", "swampBlueDeer", "hypostasis"]
ENEMIES = ["vampireMosquito", "sickRat", "emberedVanguard", "omnieye", "witch", "giantSpider", "troll"]
SUMMON_AT = [(12, 40), (16, 40), (20, 40), (24, 40), (28, 40)]
ENEMY_AT = [(12, 36), (16, 36), (20, 36), (24, 36), (12, 31), (16, 31), (20, 31), (24, 31)]
PARTY = ("aldric", "kaelFinal", "conjurer", "neera", "salazar", "voss")


def new_set(entry):
    poses = entry["poses"]
    idle = next((p for p in poses if p["pose"] == "idle"), poses[0])
    return bool(idle.get("medium") and idle.get("light")) and max(p.get("frames", 0) for p in poses) > 36


def write(path, text):
    """Through a file beside it, swapped in at once (a plain open for writing was refused while the game had active.json open)."""
    tmp = path + ".tmp"
    open(tmp, "w", encoding="utf-8").write(text)
    os.replace(tmp, path)


def main():
    classes = {**json.load(open(EMBER, encoding="utf-8"))["classes"], **json.load(open(RULES, encoding="utf-8"))["classes"]}
    roster = {e["key"]: e for e in json.load(open(ROSTER, encoding="utf-8"))["heroes"]}
    for c in SUMMONS + ENEMIES:
        assert c in classes and c in roster and new_set(roster[c]), f"{c}: not a unit with new art"
    assert len(set(SUMMONS + ENEMIES)) == len(SUMMONS + ENEMIES)
    tpl = json.load(open(TEMPLATE, encoding="utf-8"))
    party = [u for u in tpl["draft"]["playerSpawns"] if u["classId"] in PARTY]
    level = tpl["draft"]["enemySpawns"][0].get("level", 15)
    name = lambda c: classes[c].get("name", c)
    briefing = (f"As invocações com arte nova no seu grupo: {', '.join(name(c) for c in SUMMONS)}; "
                f"contra monstros variados: {', '.join(name(c) for c in ENEMIES)}.")
    objective = "Ver cada invocação andar, atacar, levar dano e cair"
    m = copy.deepcopy(tpl)
    d = m["draft"]
    m["serial"], m["savedAt"] = VERSION, int(time.time() * 1000)
    d.update(id=MID, title=TITLE, briefing=briefing, objective=objective)
    d["playerSpawns"] = copy.deepcopy(party) + [
        {"name": name(c), "classId": c, "x": x, "y": y, "level": level, "useClassSprite": True} for c, (x, y) in zip(SUMMONS, SUMMON_AT)]
    d["enemySpawns"] = [{"name": name(c), "classId": c, "x": x, "y": y, "level": level, "useClassSprite": True}
                        for c, (x, y) in zip(ENEMIES, ENEMY_AT)]
    d["neutralSpawns"] = []
    path = os.path.join(MAPS, f"{MID}{VERSION:03d}.json")
    open(path, "w", encoding="utf-8").write(json.dumps(m, indent=2, ensure_ascii=False) + "\n")
    active = json.loads(open(ACTIVE, encoding="utf-8").read())
    active[MID] = VERSION
    write(ACTIVE, json.dumps(dict(sorted(active.items())), indent=2, ensure_ascii=False) + "\n")
    camp_text = open(CAMPAIGN, encoding="utf-8").read()
    camp = json.loads(camp_text)
    entry = {"id": MID, "index": 0, "title": TITLE, "place": "Teste", "briefing": briefing, "objective": objective, "win": "rout",
             "mapFile": f"{MID}000.json"}
    at = next((k for k, x in enumerate(camp["missions"]) if x.get("id") == MID), None)
    if at is None:
        at = next(k for k, x in enumerate(camp["missions"]) if x.get("id") == "monster-testing-d") + 1
        camp["missions"].insert(at, entry)
    else:
        camp["missions"][at] = entry
    write(CAMPAIGN, json.dumps(camp, ensure_ascii=False, separators=(",", ":")) + ("\n" if camp_text.endswith("\n") else ""))
    print(path, len(d["enemySpawns"]), "enemies,", len(d["playerSpawns"]), "on the party's side")


if __name__ == "__main__":
    main()
