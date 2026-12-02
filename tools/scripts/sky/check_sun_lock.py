"""THE SUN IS LOCKED (the user, 2026-12-01: "make sure there is a lock to never change it again").

The game's sun is Sol 002 (shaders/atmosphere.hlsli, from "// Sol 002 (" to "// The night sky held"; the default "Sol" = 3 in
apps/sandbox/MapStage.h and main.cpp). Another agent changed the default with no order on 2026-11-30 and the user lost a night
getting his sun back. This check runs in every build of the game (apps/sandbox/CMakeLists.txt, target SunLock) and STOPS the
build when any of those lines differ from the recorded ones (sun-lock.json, beside this file).

NO AGENT changes the sun, its default, this script or sun-lock.json on its own. Only when the user, in his own words in the chat,
orders a change to the sun: make it, then run  python -I tools/scripts/sky/check_sun_lock.py <repo> --record  and tell him.
"""
import hashlib
import json
import re
import sys
from pathlib import Path


def norm(text):
    return "\n".join(line.rstrip() for line in text.replace("\r\n", "\n").split("\n"))


def parts(repo):
    out = {}
    shader = norm((repo / "shaders" / "atmosphere.hlsli").read_text(encoding="utf-8"))
    a, b = shader.find("// Sol 002 ("), shader.find("// The night sky held")
    if a < 0 or b < a:
        raise SystemExit("SUN LOCK: the Sol 002 block is gone from shaders/atmosphere.hlsli. Put the sun back (git) before building.")
    out["shader: Sol 002 block"] = shader[a:b]
    calls = [l.strip() for l in shader.split("\n") if "sunDisc002(f, a, dir" in l or "sunGlare002(f, a, dir)" in l or "sunLook ==" in l]
    out["shader: where the sun is drawn"] = "\n".join(calls)
    stage = norm((repo / "apps" / "sandbox" / "MapStage.h").read_text(encoding="utf-8"))
    main = norm((repo / "apps" / "sandbox" / "main.cpp").read_text(encoding="utf-8"))

    def code(text, pattern, name):
        m = re.search(pattern, text, re.M)
        if not m:
            raise SystemExit(f"SUN LOCK: the line '{name}' is gone or changed. The sun is locked: put it back (git) before building.")
        return m.group(0).split("//")[0].strip()

    out["MapStage.h: options default"] = code(stage, r"^\s*int sunDisc = \d+;.*$", "int sunDisc = N;")
    out["MapStage.h: panel default"] = code(stage, r"^\s*int sunSize_ = \d+;.*$", "int sunSize_ = N;")
    out["MapStage.h: clamp"] = code(stage, r"^\s*sunSize_ = std::clamp\(options\.sunDisc.*$", "sunSize_ = std::clamp(options.sunDisc, ...)")
    out["MapStage.h: disc size"] = code(stage, r"^\s*const float sunDegrees = .*$", "const float sunDegrees = ...")
    out["MapStage.h: look"] = code(stage, r"^\s*lighting\.sunLook = .*$", "lighting.sunLook = ...")
    out["main.cpp: default"] = code(main, r"^\s*int sunDisc = \d+;.*$", "int sunDisc = N;")
    return {k: hashlib.sha256(v.encode("utf-8")).hexdigest() for k, v in out.items()}


def main():
    repo = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parents[3]
    record = Path(__file__).with_name("sun-lock.json")
    now = parts(repo)
    if "--record" in sys.argv:
        record.write_text(json.dumps(now, indent=2) + "\n", encoding="utf-8")
        print("sun lock recorded:", record)
        return 0
    if not record.exists():
        print("SUN LOCK: sun-lock.json is missing. The sun is locked: restore tools/scripts/sky/sun-lock.json (git) before building.")
        return 1
    want = json.loads(record.read_text(encoding="utf-8"))
    bad = [k for k in want if now.get(k) != want[k]] + [k for k in now if k not in want]
    if bad:
        print("=" * 100)
        print("SUN LOCK: THE SUN WAS CHANGED AND IT IS LOCKED (the user, 2026-12-01: 'make sure there is a lock to never change it again').")
        for k in bad:
            print("  changed:", k)
        print("Put those lines back as they were (git). Do NOT re-record the lock, do NOT edit this check, unless the user himself")
        print("ordered a change to the sun in the chat. See tools/scripts/sky/check_sun_lock.py and AGENTS.md.")
        print("=" * 100)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
