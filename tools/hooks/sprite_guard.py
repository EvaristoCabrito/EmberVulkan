"""Claude Code hook for sprite work in EmberEngineB (the user, 2026-12-01: the sprites kept coming out bad because the agent never opened
docs/SPRITE_STANDARD.md and ran the matte without --crop; "eu ja falei milhoes de vezes que é para ser mais que isso").

Wired in .claude/settings.local.json:
- PostToolUse on Read: reading docs/SPRITE_STANDARD.md writes a marker for this session (build/.sprite-standard-read/<session_id>).
- PreToolUse on Bash / PowerShell:
  (the crop: video_matte.py finds it by itself when none is given and has no whole-frame mode, so nothing to refuse here)
  any command that runs a sprite step (video_matte.py, video_sprite.py, an *-after-matte.py, apply_sprite_overrides.py,
     match_set_light.py, quality_copies.py, cook-once.py, or a Python script in build/video-cut) is refused until
     docs/SPRITE_STANDARD.md was read in this session.
Only the agent's own commands; the queues already running are not touched. Reads JSON on stdin, writes the decision JSON on stdout.
"""
import json
import os
import re
import sys

ROOT = r"C:\EmberEngineB"
MARKS = os.path.join(ROOT, "build", ".sprite-standard-read")
STEP = re.compile(r"video_matte\.py|video_sprite\.py|after-matte\.py|apply_sprite_overrides\.py|match_set_light\.py|quality_copies\.py|"
                  r"cook-once\.py|video-cut[\\/][^\s\"']+\.py", re.I)
RUNS = re.compile(r"python|py\.exe|Start-Process|Win32_Process|Invoke-CimMethod|\$py\b", re.I)


def deny(reason):
    print(json.dumps({"hookSpecificOutput": {"hookEventName": "PreToolUse", "permissionDecision": "deny",
                                             "permissionDecisionReason": reason}}))
    sys.exit(0)


def main():
    try:
        d = json.load(sys.stdin)
    except Exception:
        return
    sid = str(d.get("session_id") or "unknown")
    event = d.get("hook_event_name", "")
    tool = d.get("tool_name", "")
    ti = d.get("tool_input") or {}
    if event == "PostToolUse" and tool == "Read":
        p = str(ti.get("file_path", "")).replace("/", "\\").lower()
        if p.endswith("docs\\sprite_standard.md"):
            os.makedirs(MARKS, exist_ok=True)
            open(os.path.join(MARKS, sid), "w").write("read")
        return
    if event != "PreToolUse" or tool not in ("Bash", "PowerShell"):
        return
    cmd = str(ti.get("command", ""))
    if not (STEP.search(cmd) and RUNS.search(cmd)) or "py_compile" in cmd:
        return
    # video_matte.py finds the figure's crop by itself since 2026-12-01 (autocrop) and has no whole-frame mode at all
    if not os.path.exists(os.path.join(MARKS, sid)):
        deny("SPRITE GUARD: read docs/SPRITE_STANDARD.md in full first (Read tool) and follow it item by item: the crop (1), the light "
             "with the face at 0.23-0.25 seen at the game's night next to Kael and Vespera (3), the check pictures looked at before saying "
             "done (5). Then run this again.")


if __name__ == "__main__":
    main()
