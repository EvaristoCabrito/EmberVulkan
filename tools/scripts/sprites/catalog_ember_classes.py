"""EmberEngine's own unit classes (content/ember-classes.json) into the Map Editor's catalog (content/data/editor-catalog.json), so
they can be placed on a map and the scene builder draws them: the class's art (its catalog entry's idle pose in
build/scenes/roster.json: set, clip, box, size, frames, pace; a two-hex body centred over its two hexes), its name and role
in the editor's class list, its sprite; and EmberEngine's own heroes (newHero entries of content/sprite-overrides.json with a
classId) into the editor's hero list. Idempotent; run after apply_sprite_overrides.py (which makes the roster entries) and again
after export_editor_catalog.ts rewrites the catalog.

    python -I tools/scripts/sprites/catalog_ember_classes.py
"""
import json
import os

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))


def main():
    classes = json.load(open(os.path.join(ROOT, "content", "ember-classes.json"), encoding="utf-8"))["classes"]
    roster = json.load(open(os.path.join(ROOT, "build", "scenes", "roster.json"), encoding="utf-8"))
    path = os.path.join(ROOT, "content", "data", "editor-catalog.json")
    catalog = json.load(open(path, encoding="utf-8"))
    editor = catalog["editor"]
    for key, c in classes.items():
        hero = next((h for h in roster["heroes"] if h.get("key") == key), None)
        idle = next((p for p in (hero or {}).get("poses", []) if p["pose"] == "idle"), None)
        if idle is None:
            raise SystemExit(f"{key}: no idle pose in the roster (run apply_sprite_overrides.py first)")
        art = {"key": key, "sprite": c["sprite"], "set": idle["set"], "clip": idle["clip"], "box": idle["box"], "nat": idle["nat"],
               "frames": idle["frames"], "pace": idle["pace"], "reversed": bool(hero.get("reversed", False))}
        if c.get("size", 1) == 2:
            art["front"] = [0, 1]  # the body = its hex and the one to its right; the card stands between them
        catalog["classes"][key] = art
        editor["classes"][key] = {"name": c["name"], "role": c.get("role", ""), "summon": False}
        if key not in editor["classOrder"]:
            editor["classOrder"].append(key)
        editor["classSprite"][key] = c["sprite"]
        print(f"{key}: {c['name']} ({idle['set']}/{idle['clip']}, box {idle['box']}, size {c.get('size', 1)})")
    # EmberEngine's own hero classes (content/ember-classes.json heroClasses; the Cruzado, 2026-10-25): in the editor's class list with
    # their placeholder art, and each one's hero (editorHero) in the hero list, placed by name as a player spawn
    hero_classes = json.load(open(os.path.join(ROOT, "content", "ember-classes.json"), encoding="utf-8")).get("heroClasses", {})
    for key, c in hero_classes.items():
        hero = next((h for h in roster["heroes"] if h.get("key") == c["sprite"]), None)
        idle = next((p for p in (hero or {}).get("poses", []) if p["pose"] == "idle"), None)
        if idle is None:
            # Kael's and Garam's classes (2026-11-13) stand on the stand-in "defaultWarrior", which has no roster art: their heroes are
            # drawn with their own. Left out of the editor's class list (said here), never stopping the units behind them (2026-11-17)
            print(f"{key}: no idle pose for its sprite {c['sprite']} in the roster; hero class left out of the editor's class list")
            continue
        art = {"key": c["sprite"], "sprite": c["sprite"], "set": idle["set"], "clip": idle["clip"], "box": idle["box"], "nat": idle["nat"],
               "frames": idle["frames"], "pace": idle["pace"], "reversed": bool(hero.get("reversed", False))}
        catalog["classes"][key] = art
        editor["classes"][key] = {"name": c["name"], "role": c.get("role", ""), "summon": False}
        if key not in editor["classOrder"]:
            editor["classOrder"].append(key)
        editor["classSprite"][key] = c["sprite"]
        if c.get("editorHero"):
            catalog["heroes"][c["editorHero"]] = dict(art, classId=key)
            if not any(h["name"] == c["editorHero"] for h in editor["editorHeroes"]):
                editor["editorHeroes"].append({"name": c["editorHero"], "classId": key})
        print(f"{key}: {c['name']} (hero class, {idle['set']}/{idle['clip']}, box {idle['box']})")
    # EmberEngine's own heroes (content/sprite-overrides.json sets whose newHero is a "hero" with a classId; Isolde, 2026-10-24): placed
    # by name as a player spawn (the editor's hero list), drawn with their idle, playing by their class's rules
    overrides = json.load(open(os.path.join(ROOT, "content", "sprite-overrides.json"), encoding="utf-8"))
    # a reuse entry's own hero (OldNeera, 2026-11-20: the old Neera's poses kept as a hero of their own) is listed the same way
    own = overrides.get("sets", []) + [{"hero": ru["heroes"][0], "set": ru["newHero"].get("sprite"), "newHero": ru["newHero"]}
                                       for ru in overrides.get("reuse", []) if "newHero" in ru]
    for st in own:
        nh = st.get("newHero")
        if not nh or nh.get("group") != "hero" or "classId" not in nh:
            continue
        hero = next((h for h in roster["heroes"] if h.get("key") == st["hero"]), None)
        idle = next((p for p in (hero or {}).get("poses", []) if p["pose"] == "idle"), None)
        if idle is None:
            # a hero not yet in the roster (2026-12-01: the old Vespera and the old Isolde, renamed vesperaTest / isoldeV1 when their new
            # sets took the names, never applied under the new name; the cook's catalog stopped there and nothing was written): left out
            # with a note until its apply, never stopping the others (as the hero classes above)
            print(f"{st['hero']}: not in the roster yet (no idle pose); left out of the editor's hero list until its apply")
            continue
        catalog["heroes"][nh["name"]] = {"classId": nh["classId"], "key": st["hero"], "sprite": nh.get("sprite", st["set"]), "set": idle["set"],
                                         "clip": idle["clip"], "box": idle["box"], "nat": idle["nat"], "frames": idle["frames"],
                                         "pace": idle["pace"], "reversed": bool(nh.get("reversed", False))}
        listed = editor["editorHeroes"]
        if not any(h["name"] == nh["name"] for h in listed):
            listed.append({"name": nh["name"], "classId": nh["classId"]})
        print(f"{nh['name']}: hero, class {nh['classId']} ({idle['set']}/{idle['clip']}, box {idle['box']})")
    text = json.dumps(catalog, ensure_ascii=False, separators=(",", ":"))
    json.loads(text)
    with open(path + ".tmp", "w", encoding="utf-8") as f:
        f.write(text)
    os.replace(path + ".tmp", path)


if __name__ == "__main__":
    main()
