"""Every cut version of a clip kept and switchable (the user, 2026-11-30, Voss's walks: "make sure you dont overwrite and allow me to go
back between versions").

A version = the clip's recipe in the cut specs (cut.json, cut-64-media.json, cut-36-media.json) + what the game reads from the cut results
(cut-result.json, -64-media, -36-media, -cine-media: frame folder pattern, box, timing). Each version cuts into its own folders (its own
`version`), so the frames of every version stay on disk; switching only rewrites the spec and result entries and applies the hero again
(no cut). Kept in content/sprites/<set>/versions.json, which also says which version is in the game ("active").

    python -I tools/scripts/sprites/clip_versions.py list <set dir>
    python -I tools/scripts/sprites/clip_versions.py save <set dir> <clip> <name> [--note text]   # the clip as it is now (spec + result)
    python -I tools/scripts/sprites/clip_versions.py use  <set dir> <clip> <name> [--apply <hero>]  # put that version back in the game

`use` refuses a version whose frame folders are missing. With --apply the hero is applied alone (the cook waits for the one cook).
"""
import argparse
import json
import os
import time

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
SPECS = ("cut.json", "cut-64-media.json", "cut-36-media.json")
RESULTS = ("cut-result.json", "cut-result-64-media.json", "cut-result-36-media.json", "cut-result-cine-media.json")


def load(p):
    return json.load(open(p, encoding="utf-8"))


def save_json(p, d):
    text = json.dumps(d, indent=1, ensure_ascii=False) + "\n"
    with open(p + ".tmp", "w", encoding="utf-8") as f:
        f.write(text)
    os.replace(p + ".tmp", p)


def versions_path(here):
    return os.path.join(here, "versions.json")


def read_versions(here):
    p = versions_path(here)
    return load(p) if os.path.exists(p) else {"about": "Every cut version of a clip, kept and switchable (tools/scripts/sprites/clip_versions.py; "
                                                       "the user, 2026-11-30: \"allow me to go back between versions\"). Never delete a "
                                                       "version's frame folders without his yes.", "clips": {}, "active": {}}


def snapshot(here, clip):
    spec, result = {}, {}
    for n in SPECS:
        p = os.path.join(here, n)
        if os.path.exists(p):
            c = next((c for c in load(p)["clips"] if c["clip"] == clip), None)
            if c:
                spec[n] = c
    for n in RESULTS:
        p = os.path.join(here, n)
        if os.path.exists(p):
            e = load(p)["clips"].get(clip)
            if e:
                result[n] = e
    return spec, result


def folders(version):
    return sorted({os.path.dirname(e["pattern"]) for e in version["result"].values()})


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("cmd", choices=("list", "save", "use"))
    ap.add_argument("setdir")
    ap.add_argument("clip", nargs="?")
    ap.add_argument("name", nargs="?")
    ap.add_argument("--note", default="")
    ap.add_argument("--apply", default="")
    a = ap.parse_args()
    here = os.path.abspath(a.setdir)
    v = read_versions(here)
    if a.cmd == "list":
        for clip, vs in v["clips"].items():
            for name, ver in vs.items():
                mark = "  <- in the game" if v["active"].get(clip) == name else ""
                ok = all(os.path.isdir(os.path.join(ROOT, f)) for f in folders(ver))
                print(f"{clip}: {name}{mark} | {ver.get('note', '')} | frames {'on disk' if ok else 'MISSING'}: {', '.join(folders(ver))}")
        return
    if a.cmd == "save":
        spec, result = snapshot(here, a.clip)
        v["clips"].setdefault(a.clip, {})[a.name] = {"note": a.note, "saved": time.strftime("%Y-%m-%d %I:%M %p"), "spec": spec, "result": result}
        v["active"][a.clip] = a.name
        save_json(versions_path(here), v)
        print(f"saved {a.clip} as {a.name}: {', '.join(folders(v['clips'][a.clip][a.name]))}")
        return
    ver = v["clips"].get(a.clip, {}).get(a.name)
    if not ver:
        raise SystemExit(f"no version {a.name} of {a.clip}; `list` shows them")
    missing = [f for f in folders(ver) if not os.path.isdir(os.path.join(ROOT, f))]
    if missing:
        raise SystemExit(f"{a.name}: frame folders missing ({', '.join(missing)}): not switched")
    for n, c in ver["spec"].items():
        p = os.path.join(here, n)
        d = load(p)
        i = next((i for i, x in enumerate(d["clips"]) if x["clip"] == a.clip), None)
        if i is None:
            d["clips"].append(c)
        else:
            d["clips"][i] = c
        save_json(p, d)
    for n, e in ver["result"].items():
        p = os.path.join(here, n)
        d = load(p)
        d["clips"][a.clip] = e
        save_json(p, d)
    v["active"][a.clip] = a.name
    save_json(versions_path(here), v)
    print(f"{a.clip}: {a.name} back in the specs and results")
    if a.apply:
        import importlib.util
        set_name = load(os.path.join(here, "cut.json"))["set"]
        os.environ["APPLY_SKIP_INCOMPLETE"] = "1"
        os.chdir(ROOT)
        s = importlib.util.spec_from_file_location("prev", os.path.join(ROOT, "build", "video-cut", "kael-v3c", "after-matte.py"))
        prev = importlib.util.module_from_spec(s)
        s.loader.exec_module(prev)
        prev.STAMP = time.strftime("%Y%m%d") + f"-before-{set_name}-{a.clip}-{a.name}".replace(" ", "-")
        prev.HEROES = [a.apply]
        prev.NEW_SETS = {set_name, f"{set_name}-64-media", f"{set_name}-36-media", f"{set_name}-cine-media"}
        prev.UNCHANGED_HEROES = []
        prev.apply()
        prev.cook()  # with defer-cook.flag: left to the one cook
        print(f"{a.apply} applied; the game gets it at the one cook")


if __name__ == "__main__":
    main()
