"""The ONE cut turn every video_sprite.py run passes before it cuts, whoever started it (the user, 2026-12-05: "what is the matter
with this line were everyone just cuts thought ?", then "Sim, pode pôr", "mas sem parar nada", "só nao deixar invadirem anymore").

Five agents' scripts had started five cuts at once (the limit is two) with 0.7 GB of memory free. Each agent's script waited for what
its author chose, or for nothing. Now video_sprite.py itself waits here, so no script can cut past the line:

  - arrival order: a cut goes only when fewer than 2 top-level video_sprite.py runs started before it (by start time, then pid) are
    still alive. The ones started before count whether they cut or still wait, so the line is first come, first served;
  - with another cut already running it also needs 8 GB of memory free (the cut lanes' old rule); the first in line goes at once;
  - no cut starts while Cooker.exe runs (a cook reads what cuts write);
  - a cut started by another video_sprite.py (the Cinemática copy after cut.json) belongs to its parent's turn and never waits.

Nothing running is stopped: this only holds runs that have not started cutting yet. While it waits it writes
build/video-cut/cut-turn/<pid>.json (the status app shows it as "waiting for the cut turn") and deletes it when its turn comes.
"""
import json
import os
import subprocess
import sys
import time

LIMIT = 2
FREE_GB = 8.0
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
DIR = os.path.join(ROOT, "build", "video-cut", "cut-turn")

PS = ("$p = @(Get-CimInstance Win32_Process -Filter \"Name='python.exe' OR Name='Cooker.exe'\" | "
      "Select-Object ProcessId, ParentProcessId, Name, CommandLine, @{n='t';e={$_.CreationDate.ToString('o')}}); "
      "$os = Get-CimInstance Win32_OperatingSystem; "
      "[pscustomobject]@{procs=$p; free=$os.FreePhysicalMemory} | ConvertTo-Json -Depth 3 -Compress")


def _look():
    out = subprocess.run(["powershell", "-NoProfile", "-Command", PS], capture_output=True, text=True,
                         creationflags=0x08000000).stdout
    d = json.loads(out)
    procs = d.get("procs") or []
    if isinstance(procs, dict):
        procs = [procs]
    return procs, (d.get("free") or 0) / 1048576.0


def wait(what=""):
    """2026-12-05, after the PC shut itself down at 9:01 AM (the user: "stop doing all heavy processes at once", "é o CPU"): a cut now
    takes the ONE heavy turn (heavy_turn.py), shared with the mattes and every other heavy run: one at a time, arrival order. The
    two-cut line below is kept unused."""
    if os.environ.get("CUT_TURN_HELD"):
        return
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import heavy_turn
    heavy_turn.enter(f"cut {what}")


def _two_cut_wait(what=""):
    if os.environ.get("CUT_TURN_HELD"):
        return
    me = os.getpid()
    os.makedirs(DIR, exist_ok=True)
    mark = os.path.join(DIR, f"{me}.json")
    said = None
    try:
        while True:
            try:
                procs, free = _look()
            except Exception:           # nothing readable: never hold a cut forever on a broken check
                break
            cuts = {p["ProcessId"]: p for p in procs if p.get("Name", "").lower() == "python.exe"
                    and "video_sprite.py" in (p.get("CommandLine") or "")}
            top = [p for p in cuts.values() if p.get("ParentProcessId") not in cuts]
            mine = cuts.get(me)
            if not mine:
                break
            key = (mine["t"], me)
            ahead = [p for p in top if (p["t"], p["ProcessId"]) < key]
            cooking = any(p.get("Name", "").lower() == "cooker.exe" for p in procs)
            if not ahead and not cooking:
                break
            if len(ahead) < LIMIT and free >= FREE_GB and not cooking:
                break
            why = ("a cook (Cooker.exe) is running" if cooking else
                   f"{len(ahead)} cut{'s' if len(ahead) != 1 else ''} started before it" +
                   (f" ({len(ahead)} of {LIMIT} places taken)" if len(ahead) >= LIMIT else
                    f", and only {free:.1f} GB of memory free (needs {FREE_GB:.0f} GB beside another cut)"))
            if why != said:
                print(f"{time.strftime('%I:%M %p')} waiting for the cut turn: {why}", flush=True)
                said = why
            with open(mark, "w", encoding="utf-8") as f:
                json.dump({"pid": me, "what": what, "why": why, "ahead": [p["ProcessId"] for p in ahead],
                           "since": os.path.getctime(mark) if os.path.exists(mark) else time.time(), "at": time.time()}, f)
            time.sleep(30)
    finally:
        try:
            os.remove(mark)
        except OSError:
            pass
    if said:
        print(f"{time.strftime('%I:%M %p')} cut turn: going", flush=True)
    os.environ["CUT_TURN_HELD"] = "1"       # its own Cinemática copy runs inside this turn


if __name__ == "__main__":
    wait(" ".join(sys.argv[1:]))
