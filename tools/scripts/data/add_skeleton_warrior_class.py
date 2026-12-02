"""The Skeleton Warrior's own class (the user, 2026-11-30: "I think the skeleton man is almost ready, he should be in that map too": the
WolfMoon test map; every new unit gets its own class, memory new-units-own-class). Idempotent.

Working numbers, the user's to set: the Embered Zombie's (the closest unit: undead, one hex, a melee blow): its stats row in
class-stats.json, mov 3, a 1D8 blow, no spells (his "cast" pose is not used yet), plus "undead": true (Expulsar Mortos-Vivos takes him).
His art is already in the game (sprite-overrides.json set "skeleton-warrior", hero "skeletonWarrior", in build/scenes/roster.json); the
editor's catalog entry is read from that roster idle pose, as catalog_ember_classes.py writes it.

    python -I tools/scripts/data/add_skeleton_warrior_class.py
"""
import json
import os

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
KEY, SPRITE = "skeletonWarrior", "skeleton-warrior"
ABOUT = ("A new unit from the user's videos (Attachments/Monsters/Skeleton Warrior; the user, 2026-11-30: \"he should be in that map\"). "
         "Working numbers, the user's to set: the Embered Zombie's (undead, 1 hex, mov 3, a 1D8 blow, its stats row), no spells.")


def load(rel):
    return json.load(open(os.path.join(ROOT, rel), encoding="utf-8"))


def save(rel, data):
    """These files are written indent 2 (they read back the same); the trailing newline kept as it was."""
    p = os.path.join(ROOT, rel)
    nl = open(p, encoding="utf-8").read().endswith("\n")
    open(p, "w", encoding="utf-8").write(json.dumps(data, indent=2, ensure_ascii=False) + ("\n" if nl else ""))


# ember-classes.json does not read back the same through json: the entry goes in as text after the Sick Rat's, in the same layout
p = os.path.join(ROOT, "content", "ember-classes.json")
text = open(p, encoding="utf-8").read()
ec = json.loads(text)
zombie = ec["classes"]["emberedZombie"]
entry = {"name": "Guerreiro Esqueleto", "nameEn": "Skeleton Warrior", "role": "Morto-vivo", "sprite": SPRITE, "size": 1,
         "mov": zombie.get("mov", 3), "strikesWith": "atk", "weapon": dict(zombie["weapon"]), "resistances": {}, "spells": {},
         "spellList": [], "undead": True, "about": ABOUT}
if KEY not in ec["classes"]:
    at = text.index('    "sickRat": {')
    _, end = json.JSONDecoder().raw_decode(text, text.index("{", at))
    body = json.dumps(entry, indent=2, ensure_ascii=False).replace("\n", "\n    ")
    text = text[:end] + f',\n    "{KEY}": ' + body + text[end:]
    assert json.loads(text)["classes"][KEY]["sprite"] == SPRITE
    open(p, "w", encoding="utf-8").write(text)

cs = load("content/data/class-stats.json")
cs["classes"][KEY] = cs["classes"]["emberedZombie"]
save("content/data/class-stats.json", cs)

cl = load("content/data/classes.json")
cl["classes"][KEY] = {"mov": zombie.get("mov", 3)}
save("content/data/classes.json", cl)

roster = load("build/scenes/roster.json")
hero = next(h for h in roster["heroes"] if h.get("key") == KEY)
idle = next(p for p in hero["poses"] if p["pose"] == "idle")
cat = load("content/data/editor-catalog.json")
cat["classes"][KEY] = {"key": KEY, "sprite": SPRITE, "set": idle.get("set", SPRITE), "clip": idle.get("clip", "base"), "box": idle["box"],
                       "nat": idle.get("nat"), "frames": idle["frames"], "pace": idle["pace"], "reversed": False}
if cat["classes"][KEY]["nat"] is None:
    cat["classes"][KEY].pop("nat")
cat["editor"]["classes"][KEY] = {"name": "Guerreiro Esqueleto", "role": "Morto-vivo", "summon": False}
if KEY not in cat["editor"]["classOrder"]:
    cat["editor"]["classOrder"].append(KEY)
cat["editor"]["classSprite"][KEY] = SPRITE
save("content/data/editor-catalog.json", cat)
print("class", KEY, "written:", entry["weapon"], "mov", entry["mov"], "| catalog frames", idle["frames"])
