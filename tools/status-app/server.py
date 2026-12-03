"""EmberEngineB background work: a read-only status page of every sprite job running on this PC.

    python -I tools/status-app/server.py [--port 8737] [--once] [--open]

STATUS.bat (in the EmberEngineB folder) starts it with pythonw (no window) and --open: the page opens in the default browser; when the reader is
already running, --open only opens the page.

http://127.0.0.1:8737/ is the page (index.html next to this file), /api/status the data it shows. The user, 2026-11-26: "cant you just
make a proper app that shows what youre doing and doesnt look like a DOS trash?"; it replaces the console progress tables.

It READS: the Windows process list (command lines and start times), the alpha-NNNN.png files in the matte folders, the clip folders
of a cut, the tails of the queue logs, the queue scripts (build/video-cut/*.ps1, run_all.ps1, the Python matte lanes fila-*.py) and
build/RODANDO.md. It never starts, stops, reorders or relaunches a job, opens no window and answers only this PC (127.0.0.1). One snapshot at
most every 10 s, whatever the number of open pages; queue scripts, specs, folder counts and log tails are cached until their files change.
Speeds and finish times are only measured ones: the time between the newest alpha files of a running matte (or the "s a frame" its log
writes), the time per part of a running cut.

The saved list (the user, 2026-11-29: "é para salvar tudo sempre nunca perder o tracking de nenhum trabalho programado"): every job any
queue script on disk puts in line, of any age, and every job seen running is kept in build/status-app/saved-list.json for good (a backup
copy beside it, hourly). Nothing is ever taken off it: a job only moves between running, in line, still to do and done. The reader records
every 30 s while it runs, page open or not; that file is the only thing it writes. --saved-list names another file (a test copy).
--once prints one snapshot as JSON (and records it) and exits.
"""
import argparse
import ast
import ctypes
import json
import os
import re
import shutil
import socket
import sys
import threading
import time
import traceback
import webbrowser
from ctypes import wintypes
from datetime import datetime
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
VC = os.path.join(ROOT, "build", "video-cut")
NOTES = os.path.join(ROOT, "build", "RODANDO.md")
SNAPSHOT_EVERY = 10.0      # seconds: the page asks every 15 s; more pages never mean more work
NC = os.path.normcase


# ------------------------------------------------------------------------------------------------------------------- words for people
def clock(ts, now):
    """12-hour clock, the day named when it is not today (the user reads 3:45 PM, never 15:45)."""
    if not ts:
        return None
    dt = datetime.fromtimestamp(ts)
    s = dt.strftime("%I:%M %p").lstrip("0")
    days = (dt.date() - datetime.fromtimestamp(now).date()).days
    if days == 0:
        return s
    if days == 1:
        return "tomorrow " + s
    if days == -1:
        return "yesterday " + s
    return f"{dt.strftime('%a %b')} {dt.day}, {s}"


def span(sec):
    sec = max(0, int(round(sec)))
    if sec < 60:
        return "under a minute"
    m = sec // 60
    if m < 60:
        return f"{m} min"
    h, m = divmod(m, 60)
    if h < 48:
        return f"{h} h {m:02d} min"
    return f"{h // 24} days {h % 24} h"


def cap(s):
    return s[:1].upper() + s[1:] if s else s


def titled(s):
    return " ".join(w[:1].upper() + w[1:] for w in re.sub(r"[-_]+", " ", s).split())


FOLDER_UNITS = {
    "garran-human": "Garam", "garam-r": "Garam", "garam": "Garam", "moonwarden-v01": "Garam", "neera": "Neera", "vespera": "Vespera",
    "vespera-src": "Vespera", "carnivorous-plant": "Carnivorous Plant", "sapling": "Sapling", "radiant-r": "Radiant Familiar",
    "ember-mushroom": "Ember Mushroom", "cave-troll": "Cave Troll", "horse": "Horse", "skeleton-warrior": "Skeleton Warrior",
    "deepground-beetle": "Deepground Beetle", "embered-vanguard": "Embered Vanguard", "isolde": "Isolde", "kael": "Kael",
    "aldric": "Aldric", "birolho-1": "Birolho", "birolho-legs": "Birolho Legs", "big-blue-ox": "Big Blue Ox",
    "bandit-horseman": "Bandit Horseman", "classic-boar": "Boar", "classic-stag": "Stag", "giant-beetle": "Giant Beetle",
    "giant-spider": "Giant Spider", "corrosive-slime": "Corrosive Slime", "ashes-crawler": "Ashes Crawler",
    "apparition-centre": "Apparition", "hypostasis": "Hypostasis", "telesm": "Telesm", "sickrat": "Sick Rat", "nekomata": "Nekomata",
    "omnieye": "Omnieye", "garran": "Garam", "voss": "Voss", "witch": "Witch", "bat": "Bat", "sahagin": "Sahagin",
    "garam-wolfa": "Garam Full Wolf", "garam-wolfb": "Garam Red Wolf", "garam-werewolf": "Garam Werewolf", "familiar-base": "Familiar Base",
    "garam-wolf-a": "Garam Full Wolf", "garam-wolf-b": "Garam Red Wolf", "isolde-veo-34": "Isolde", "salazar-v2": "Salazar",
}
SCRIPT_UNITS = {
    "garam": "Garam", "garran": "Garam", "neera": "Neera", "neera2": "Neera", "neera3": "Neera", "vespera": "Vespera",
    "mushroom-r": "Ember Mushroom", "troll-r": "Cave Troll", "horse-r": "Horse", "horses": "Horses", "vanguard-r": "Embered Vanguard",
    "sahagin-r": "Sahagin", "radiant-r": "Radiant Familiar", "planta-sapling": "Carnivorous Plant and Sapling",
    "birolhos-r": "Birolhos", "birolho1": "Birolho", "birolho": "Birolho", "skeleton-r": "Skeleton Warrior", "bat": "Bat",
    "isolde": "Isolde", "kael": "Kael", "aldric": "Aldric", "beetle": "Beetle", "beetle-1080": "Deepground Beetle",
    "animals": "Animals", "hypostasis": "Hypostasis", "telesm": "Telesm", "voss": "Voss", "witch": "Witch",
    "garam-wolfa": "Garam Full Wolf", "garam-wolfb": "Garam Red Wolf", "garam-werewolf": "Garam Werewolf",
    "familiar-base": "Familiar Base", "salazar-v2": "Salazar", "salazar": "Salazar", "apostasis": "Apostasis",
}
# a script whose first word names the unit (corte-unidade.py familiar: build the Familiar Base for the game)
UNIT_ARG_SCRIPTS = {"corte-unidade": ("cut it and put it into the game", "cutting it and putting it into the game")}
KEY_UNITS = {"familiar": "Familiar Base", "garam-werewolf": "Garam Werewolf", "salazar": "Salazar", "wolfa": "Garam Full Wolf",
             "wolfb": "Garam Red Wolf", "apostasis": "Apostasis"}
SPECIAL_SCRIPTS = {
    "seamless-cut": ("Every unit", "longest seamless walk loops"),
    "seamless-loops": ("Every unit", "measuring the walk loops"),
    "cook-once": ("The game", "pack every new sprite into the game (cook), once"),
    "max-loops": ("Every unit", "longest loops"),
    "max-loops-fim": ("Every unit", "longest loops, last part"),
    "redo-sonnet": ("Older units", "remake"),
    "heroes-cut": ("Heroes", "cut the sprites"),
}
TOOLS = {
    "match_set_light.py": "matching the light of the videos", "match_light.py": "matching the light of the videos",
    "quality_copies.py": "making the 64, 36 and Cinematic copies", "apply_sprite_overrides.py": "putting the sprites into the game's tables",
    "walk_stride.py": "measuring the walking steps", "video_sounds.py": "making the sounds", "check_big.py": "making the check pictures",
    "hr_matte.py": "HR matte",
}
ANIMS = {
    "idle": "standing (idle)", "base": "standing (idle)", "att": "attack", "atk": "attack", "attp": "attack", "att-shield": "shield attack",
    "hit-special": "hit and special", "special": "special attack", "cast": "spell", "idle-cast": "idle and spell",
    "moonlight-cast": "moonlight spell", "hit-react": "hit reaction", "hit": "hit reaction", "fall": "fall", "hitfall": "hit and fall",
    "hit-fall": "hit and fall", "hitandfall": "hit and fall", "hitdeath": "hit and death", "turn": "turn around",
    "leftright": "walk left and right", "lr": "walk left and right", "updown": "walk up and down", "ud": "walk up and down",
    "right": "walk right", "left": "walk left", "leftclean": "walk left", "walk-left": "walk left", "walk-right": "walk right",
    "walk": "walk", "up": "walk up (back view)", "back": "walk up (back view)", "down": "walk down (front view)",
    "shield-bash": "shield bash", "shield-defend": "shield block", "block": "block", "ds": "dagger and special",
    "glow": "glowing arrow", "triple": "three arrows", "walkatk": "walk and attack", "melee-spell": "attack and spell",
    "main": "main moves", "jaws": "snapping jaws", "studio": "flying", "side-fly": "flying sideways",
}
CLIPS = {
    "base": "standing (idle)", "atk": "attack", "atk2": "second attack", "special": "special attack", "block": "block",
    "shield-bash": "shield bash", "cast": "spell", "cast2": "second spell", "hit": "hit reaction", "turn": "turn around",
    "move": "walk right", "move-left": "walk left", "move-up": "walk up", "move-down": "walk down", "fall": "fall", "death": "death",
}
STEP_TODO = {
    "spec": "prepare the cut (sizes and light)", "light": "match the light of the videos", "cut": "cut the sprites",
    "strides": "measure the walking steps", "overrides": "add it to the game's sprite list", "apply": "put it into the game",
    "cook": "pack the sprites into the game (cook)", "previews": "make the check pictures", "clean": "clean up old frames",
    "prep": "prepare and cut", "finish": "put it into the game", "all": "every finishing step", "check": "make the check pictures",
    "sounds": "make the sounds",
}
STEP_NOW = {
    "spec": "preparing the cut (sizes and light)", "light": "matching the light of the videos", "cut": "cutting the sprites",
    "strides": "measuring the walking steps", "overrides": "adding it to the game's sprite list", "apply": "putting it into the game",
    "cook": "packing the sprites into the game (cook)", "previews": "making the check pictures", "clean": "cleaning up old frames",
    "prep": "preparing and cutting", "finish": "putting it into the game", "all": "doing every finishing step",
    "check": "making the check pictures", "sounds": "making the sounds",
}
STEP_SHORT = {
    "spec": "prepare", "light": "light", "cut": "cut", "strides": "steps", "overrides": "game list", "apply": "into the game",
    "cook": "cook", "previews": "check pictures", "clean": "clean up", "prep": "prepare and cut", "finish": "into the game",
    "all": "finish everything", "check": "check pictures", "sounds": "sounds",
}
VERSIONS = {"cut.json": "High (Alta)", "cut-64-media.json": "Medium 64 (Média)", "cut-36-media.json": "Light 36 (Leve)",
            "cut-cine-media.json": "Cinematic (Cinemática)"}


def unit_of_folder(name):
    n = name.lower()
    if n in FOLDER_UNITS:
        return FOLDER_UNITS[n]
    base = re.sub(r"-(r\d*|veo|hr|1080|v\d+|src)$", "", n)
    if base in FOLDER_UNITS:
        return FOLDER_UNITS[base]
    for k in sorted(FOLDER_UNITS, key=len, reverse=True):     # voss-recoil, voss-castv3 -> Voss
        if base.startswith(k + "-"):
            return FOLDER_UNITS[k]
    return titled(base)


def anim_of(name):
    n = name.lower()
    if n in ANIMS:
        return ANIMS[n]
    m = re.sub(r"v?\d+$", "", n)
    if m in ANIMS:
        return ANIMS[m]
    return titled(n).lower()


def matte_names(out):
    """(unit, animation) of a matte folder: build/video-cut/vespera-r/ud3 -> Vespera, walk up and down."""
    rel = os.path.relpath(out, NC(VC)) if out.startswith(NC(VC)) else os.path.basename(os.path.dirname(out)) + os.sep + os.path.basename(out)
    parts = [p for p in rel.split(os.sep) if p and p != ".."]
    if len(parts) >= 3 and re.search(r"\d{8}", parts[0]):  # achados-20261129\telesm\idle: a dated batch folder, the unit below it
        parts = parts[1:]
    if len(parts) == 1:
        return unit_of_folder(parts[0]), ""
    if len(parts) == 2 and parts[0].lower() in ANIMS:      # updown\sickrat: the move first, the unit second
        return unit_of_folder(parts[1]), anim_of(parts[0])
    if len(parts) == 2 and re.fullmatch(r"(novos|mc)-34", parts[0].lower()):   # novos-34\birolho-legs: a 3/4 walk of that unit
        return unit_of_folder(parts[1]), "3/4 walk"
    return unit_of_folder(parts[0]), anim_of(parts[-1])


def script_stem(name):
    s = os.path.basename(name).lower()
    s = re.sub(r"\.(py|ps1)$", "", s)
    s = re.sub(r"-after-matte.*$", "", s)
    s = re.sub(r"-(chain|finish\d*)$", "", s)
    s = re.sub(r"-?extra-mattes.*$", "", s)
    s = re.sub(r"-\d{8}b?$", "", s)
    return s


def unit_of_script(name):
    s = script_stem(name)
    if s in SCRIPT_UNITS:
        return SCRIPT_UNITS[s]
    for k in sorted(SCRIPT_UNITS, key=len, reverse=True):
        if s.startswith(k + "-"):
            return SCRIPT_UNITS[k]
    if s.startswith("queue-"):
        return unit_of_script(s[6:])
    return unit_of_folder(s) if s else "Sprites"       # deepground-beetle-r -> Deepground Beetle, armored-lancer -> Armored Lancer


def step_words(script, args, table):
    """(unit, what) of a script step: garam-after-matte.py cut -> Garam, cut the sprites."""
    name = os.path.basename(script).lower()
    stem = name[:-3] if name.endswith(".py") else name
    if name in TOOLS:
        return None, TOOLS[name]
    if stem in SPECIAL_SCRIPTS:
        unit, what = SPECIAL_SCRIPTS[stem]
        words = [table.get(a.lower(), a) for a in args]
        return unit, what + (": " + ", then ".join(words) if words else "")
    if stem in UNIT_ARG_SCRIPTS and args:
        key = args[0].lower()
        return KEY_UNITS.get(key) or unit_of_folder(key), UNIT_ARG_SCRIPTS[stem][0 if table is STEP_TODO else 1]
    unit = unit_of_script(name)
    words = [table.get(a.lower(), a) for a in args if a.lower() not in ("both",)]
    if not words:
        return unit, ("every finishing step" if table is STEP_TODO else "doing every finishing step") if "after-matte" in stem \
            else f"step “{stem}”"
    return unit, ", then ".join(words)


def version_of(spec):
    return VERSIONS.get(os.path.basename(spec).lower(), titled(os.path.basename(spec)[:-5]))


def unit_of_spec(spec):
    return unit_of_folder(os.path.basename(os.path.dirname(spec)))


# ------------------------------------------------------------------------------------------------------------------- the process list
class PROCESSENTRY32W(ctypes.Structure):
    _fields_ = [("dwSize", wintypes.DWORD), ("cntUsage", wintypes.DWORD), ("th32ProcessID", wintypes.DWORD),
                ("th32DefaultHeapID", ctypes.c_size_t), ("th32ModuleID", wintypes.DWORD), ("cntThreads", wintypes.DWORD),
                ("th32ParentProcessID", wintypes.DWORD), ("pcPriClassBase", ctypes.c_long), ("dwFlags", wintypes.DWORD),
                ("szExeFile", ctypes.c_wchar * 260)]


class UNICODE_STRING(ctypes.Structure):
    _fields_ = [("Length", ctypes.c_ushort), ("MaximumLength", ctypes.c_ushort), ("Buffer", ctypes.c_void_p)]


WANT = {"python.exe", "pythonw.exe", "powershell.exe", "pwsh.exe", "cmd.exe", "cooker.exe"}
_api = None


def _bind():
    k32 = ctypes.WinDLL("kernel32", use_last_error=True)
    nt = ctypes.WinDLL("ntdll")
    k32.CreateToolhelp32Snapshot.restype = wintypes.HANDLE
    k32.CreateToolhelp32Snapshot.argtypes = [wintypes.DWORD, wintypes.DWORD]
    for f in (k32.Process32FirstW, k32.Process32NextW):
        f.argtypes = [wintypes.HANDLE, ctypes.POINTER(PROCESSENTRY32W)]
        f.restype = wintypes.BOOL
    k32.OpenProcess.restype = wintypes.HANDLE
    k32.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
    k32.CloseHandle.argtypes = [wintypes.HANDLE]
    k32.GetProcessTimes.argtypes = [wintypes.HANDLE] + [ctypes.POINTER(ctypes.c_ulonglong)] * 4
    k32.GetProcessTimes.restype = wintypes.BOOL
    nt.NtQueryInformationProcess.restype = ctypes.c_long
    nt.NtQueryInformationProcess.argtypes = [wintypes.HANDLE, ctypes.c_int, ctypes.c_void_p, ctypes.c_ulong, ctypes.POINTER(ctypes.c_ulong)]
    return k32, nt


def _cmdline(nt, h):
    size = ctypes.c_ulong(0)
    buf = ctypes.create_string_buffer(8192)
    st = nt.NtQueryInformationProcess(h, 60, buf, len(buf), ctypes.byref(size))   # ProcessCommandLineInformation
    if st != 0 and size.value > len(buf):
        buf = ctypes.create_string_buffer(size.value + 64)
        st = nt.NtQueryInformationProcess(h, 60, buf, len(buf), ctypes.byref(size))
    if st != 0:
        return ""
    us = UNICODE_STRING.from_buffer(buf)
    if not us.Buffer or not us.Length:
        return ""
    return ctypes.wstring_at(us.Buffer, us.Length // 2)


def _started(k32, h):
    """(when it started, the processor seconds it has used so far)."""
    c, e, k, u = (ctypes.c_ulonglong() for _ in range(4))
    if not k32.GetProcessTimes(h, ctypes.byref(c), ctypes.byref(e), ctypes.byref(k), ctypes.byref(u)):
        return None, None
    return (c.value - 116444736000000000) / 1e7, (k.value + u.value) / 1e7


def list_processes():
    """Every process (id, parent, name); command line and start time for the python / shell / Cooker ones. Read-only, no window."""
    global _api
    if _api is None:
        _api = _bind()
    k32, nt = _api
    snap = k32.CreateToolhelp32Snapshot(2, 0)
    if not snap or snap == ctypes.c_void_p(-1).value:
        raise OSError("process snapshot failed")
    out = []
    try:
        e = PROCESSENTRY32W()
        e.dwSize = ctypes.sizeof(e)
        ok = k32.Process32FirstW(snap, ctypes.byref(e))
        while ok:
            out.append({"pid": e.th32ProcessID, "ppid": e.th32ParentProcessID, "name": e.szExeFile, "cmd": "", "start": None})
            ok = k32.Process32NextW(snap, ctypes.byref(e))
    finally:
        k32.CloseHandle(snap)
    for p in out:
        if p["name"].lower() not in WANT:
            continue
        h = k32.OpenProcess(0x1000, False, p["pid"])   # PROCESS_QUERY_LIMITED_INFORMATION: reading only
        if not h:
            p["unreadable"] = True
            continue
        try:
            p["cmd"] = _cmdline(nt, h)
            p["start"], p["cpu"] = _started(k32, h)
        finally:
            k32.CloseHandle(h)
    return out


def matte_lock(procs):
    """Mattes that wait for each other and so never start (the user, 2026-11-30 3:05 AM: "matte is not running"): video_matte.py waits
    until every python process whose command line has the word video_matte.py and started before it has ended (its own parent and
    children aside), and a lane waits for the matte it runs. A lane that carries the word itself (fila-salazar-primeiro.py
    --holds-the-turn-of video_matte.py) is older than every matte another lane starts while it lives: its next matte then waits for that
    one, which waits for the lane. Returns the circle, each process once, or []."""
    word = [p for p in procs if p["name"].lower() == "python.exe" and p.get("start") and "video_matte.py" in (p.get("cmd") or "").lower()]
    real = {p["pid"] for p in word if re.search(r"sprites[\\/]+video_matte\.py", p.get("cmd") or "", re.I)}
    waits = {}
    for m in word:
        if m["pid"] in real:
            waits[m["pid"]] = [e["pid"] for e in word if e is not m and e["pid"] != m["ppid"] and e["ppid"] != m["pid"]
                               and (e["start"], e["pid"]) < (m["start"], m["pid"])]
        else:
            waits[m["pid"]] = [e["pid"] for e in word if e["ppid"] == m["pid"]]
    state, path = {}, []

    def visit(pid):
        state[pid] = 1
        path.append(pid)
        for nxt in waits.get(pid, ()):
            if state.get(nxt) == 1:
                return path[path.index(nxt):]
            if not state.get(nxt):
                found = visit(nxt)
                if found:
                    return found
        state[pid] = 2
        path.pop()
        return None

    for pid in waits:
        if not state.get(pid):
            found = visit(pid)
            if found:
                return [next(p for p in word if p["pid"] == x) for x in found]
    return []


def cut_turn_block(procs, act):
    """After-matte steps held behind one that only waits (the user, 2026-11-30 10:50 AM: "no cuts running"): every after-matte step
    waits at its start for each after-matte step started before it (animals-after-matte.py, one cut step at a time), so a step that sits
    in its own wait for mattes hours away (isolde-v2-after-matte.py all, 4:40 AM) holds every cut started after it. Only when nothing of
    the cut side moves (no cut, apply, sizes or cook, no after-matte step using the processor). Returns (since when, [the waiting steps])
    or None."""
    py = [p for p in procs if p["name"].lower() == "python.exe" and p.get("start")]
    if any(p["name"].lower() == "cooker.exe" for p in procs) or any(
            re.search(r"video_sprite\.py|apply_sprite|cook-once|cook-now|frame_scale", p.get("cmd") or "", re.I) for p in py):
        return None
    steps = sorted([p for p in py if re.search(r"-after-matte\.py", p.get("cmd") or "", re.I)], key=lambda p: (p["start"], p["pid"]))
    if not steps or any(act.get(p["pid"], 0) > 0.05 for p in steps):
        _cut_idle.clear()
        return None
    # since 2026-11-30 5 PM a step no longer waits for the older ones (animals-after-matte.py); what holds a step now is its own wait
    # (Isolde V2's probe counted itself and saw a cut forever, 11:30 PM, the user: "always a mess in this line"): steps that wait while
    # no cut, apply or cook runs, for 3 minutes or more (a gap between two cuts is not a stall), each with its log's last line
    t0 = _cut_idle.setdefault("since", time.time())
    if time.time() - t0 < 180:
        return None
    return t0, steps


_cut_idle = {}


_cpu = {}       # process id -> (start, processor seconds, when read): how busy each job is between two readings


def busy_now(procs, now):
    """{process id: processor cores in use since the reading at least 5 s before} for the processes read before; a job that sleeps
    while it waits its turn uses ~0 (the user, 2026-11-29: "diz que tem 5 trabalhos em andamento mas nenhum deles se move")."""
    out, alive = {}, set()
    for p in procs:
        if p.get("cpu") is None or not p.get("start"):
            continue
        alive.add(p["pid"])
        prev = _cpu.get(p["pid"])
        if prev and abs(prev[0] - p["start"]) < 1 and now - prev[2] >= 5:
            out[p["pid"]] = max(0.0, p["cpu"] - prev[1]) / (now - prev[2])
        if not prev or abs(prev[0] - p["start"]) >= 1 or now - prev[2] >= 5:
            _cpu[p["pid"]] = (p["start"], p["cpu"], now)
    for pid in [k for k in _cpu if k not in alive]:
        del _cpu[pid]
    for pid in [k for k in _cutwrites if k not in alive]:
        del _cutwrites[pid]
    return out


def list_processes_ps():
    """The same through Get-CimInstance, only if the direct read above ever fails (hidden: no window)."""
    import subprocess
    q = ("Get-CimInstance Win32_Process -Filter \"Name='python.exe' OR Name='pythonw.exe' OR Name='powershell.exe' OR Name='pwsh.exe' "
         "OR Name='cmd.exe' OR Name='Cooker.exe'\" | ForEach-Object { [pscustomobject]@{pid=[int]$_.ProcessId; ppid=[int]$_.ParentProcessId; "
         "name=$_.Name; cmd=$_.CommandLine; start=([DateTimeOffset]$_.CreationDate).ToUnixTimeSeconds()} } | ConvertTo-Json -Compress")
    r = subprocess.run(["powershell", "-NoProfile", "-NonInteractive", "-Command", q], capture_output=True, text=True, timeout=60,
                       creationflags=0x08000000)
    rows = json.loads(r.stdout or "[]")
    rows = rows if isinstance(rows, list) else [rows]
    return [{"pid": x["pid"], "ppid": x["ppid"], "name": x["name"], "cmd": x.get("cmd") or "", "start": x.get("start")} for x in rows]


# ------------------------------------------------------------------------------------------------------------------- files, cached
def norm(p):
    if not p:
        return ""
    p = p.strip().strip('"').strip("'")
    if not os.path.isabs(p):
        p = os.path.join(ROOT, p)
    return NC(os.path.normpath(p))


_frames = {}


def frames_in(folder, first, last, fresh=False):
    """(how many alpha-NNNN.png of first..last are in the folder, their times sorted)."""
    try:
        mt = os.stat(folder).st_mtime_ns
    except OSError:
        return 0, []
    key = (folder, first, last)
    c = _frames.get(key)
    if c and c[0] == mt and not fresh:
        return c[1], c[2]
    times = []
    try:
        with os.scandir(folder) as it:
            for e in it:
                n = e.name
                if n.startswith("alpha-") and n.endswith(".png"):
                    try:
                        i = int(n[6:-4])
                    except ValueError:
                        continue
                    if first <= i <= last:
                        times.append(e.stat().st_mtime)
    except OSError:
        return 0, []
    times.sort()
    _frames[key] = (mt, len(times), times)
    return len(times), times


_pngs = {}


def newest_png(folder):
    try:
        mt = os.stat(folder).st_mtime_ns
    except OSError:
        return None
    c = _pngs.get(folder)
    if c and c[0] == mt:
        return c[1]
    best = None
    try:
        with os.scandir(folder) as it:
            for e in it:
                if e.name.endswith(".png"):
                    t = e.stat().st_mtime
                    best = t if best is None or t > best else best
    except OSError:
        return None
    _pngs[folder] = (mt, best)
    return best


_tails = {}
_quiet = {}      # queue process id -> when it was first seen with nothing running under it


def tail(path, nbytes=8192):
    """The end of a log, NUL bytes dropped (the queue logs mix UTF-16 and UTF-8 lines). (text, modified time)."""
    try:
        st = os.stat(path)
    except OSError:
        return "", None
    key = (st.st_size, st.st_mtime_ns)
    c = _tails.get(path)
    if c and c[0] == key:
        return c[1], st.st_mtime
    try:
        with open(path, "rb") as f:
            f.seek(max(0, st.st_size - nbytes))
            b = f.read()
    except OSError:
        return "", st.st_mtime
    t = b.replace(b"\x00", b"").decode("utf-8", "replace").replace("\ufeff", "").replace("\r", "")
    _tails[path] = (key, t)
    return t, st.st_mtime


def last_line(text):
    for line in reversed(text.split("\n")):
        if line.strip():
            return line.strip()
    return ""


_json = {}


def load_json(path):
    try:
        mt = os.stat(path).st_mtime_ns
    except OSError:
        return None
    c = _json.get(path)
    if c and c[0] == mt:
        return c[1]
    try:
        with open(path, encoding="utf-8") as f:
            d = json.load(f)
    except (OSError, ValueError):
        d = None
    _json[path] = (mt, d)
    return d


# ------------------------------------------------------------------------------------------------------------------- queue scripts
# The queues are PowerShell scripts written by many sessions in a few shapes: Matte "out" "video" first last [crop] through a function;
# a $jobs array walked by foreach; Step "name" "command"; foreach ($s in 'spec', 'cut', ...) over an after-matte script; run_all.ps1's
# @{ Name = ...; Commands = @((M ...), (P 'x.py' 'step')) }. This reads them as far as they can be read: the variables, the loops over
# literal lists, the calls of its own functions, then the commands in order. Nothing in a script is ever run.
VARREF = re.compile(r"\$\(\s*\$(\w+)(?:\[(\d+)\])?\s*\)|\$\{(\w+)\}|\$(\w+)(?:\[(\d+)\])?")
BARE = re.compile(r"\$(\w+)(?:\[(\d+)\])?")
SKIP_LINE = re.compile(r"(?i)-match\b|-eq\b|-like\b|Get-CimInstance|Get-Process|Remove-Item|Out-File|Write-Host|ReadAllText|"
                       r"WriteAllText|Test-Path|\.Replace\(")
RX_MATTE = re.compile(r"(?i)_?video_matte(?:_now)?\.py[\"']?")
RX_CUT = re.compile(r"(?i)video_sprite\.py[\"']?")
RX_PY = re.compile(r"(?i)(?<![\w.\-])([\w\-][\w.\-]*)\.py\b[\"']?")
RX_COOK = re.compile(r"(?i)\bCooker\.exe\b")
RX_FUNC = re.compile(r"(?im)^[ \t]*function[ \t]+([\w-]+)[ \t]*(\(([^)]*)\))?[ \t]*\{")
RX_ASSIGN = re.compile(r"(?m)^[ \t]*\$(\w+)[ \t]*=[ \t]*")
RX_FOREACH = re.compile(r"(?i)\bforeach[ \t]*\([ \t]*\$(\w+)[ \t]+in[ \t]+")
RX_PIPE = re.compile(r"(?i)\|[ \t]*(?:ForEach-Object|%)[ \t]*\{")
RX_LIST_BEFORE = re.compile(r"((?:'[^'\n]*'|\"[^\"\n]*\")(?:[ \t]*,[ \t]*(?:'[^'\n]*'|\"[^\"\n]*\"))*|\$\w+)[ \t]*$")
RX_NAME = re.compile(r"(?m)\bName[ \t]*=[ \t]*(\"[^\"\n]*\"|'[^'\n]*')")


def strip_comments(t):
    t = re.sub(r"<#.*?#>", lambda m: re.sub(r"[^\n]", " ", m.group(0)), t, flags=re.S)
    out = []
    for line in t.split("\n"):
        q, cut, i = None, len(line), 0
        while i < len(line):
            ch = line[i]
            if q:
                if ch == "`" and q == '"':
                    i += 2
                    continue
                if ch == q:
                    q = None
            elif ch in "\"'":
                q = ch
            elif ch == "#" and (i == 0 or line[i - 1] in " \t;{(,"):
                cut = i
                break
            i += 1
        out.append(line[:cut] + " " * (len(line) - cut))
    return "\n".join(out)


def close_of(t, i, o, c):
    """Index just after the bracket that closes the one at t[i] (strings skipped)."""
    depth, q, n = 0, None, len(t)
    while i < n:
        ch = t[i]
        if q:
            if ch == "`" and q == '"':
                i += 2
                continue
            if ch == q:
                q = None
        elif ch in "\"'":
            q = ch
        elif ch == o:
            depth += 1
        elif ch == c:
            depth -= 1
            if depth == 0:
                return i + 1
        i += 1
    return n


def string_mask(t):
    m = bytearray(len(t))
    q, s, i, n = None, 0, 0, len(t)
    while i < n:
        ch = t[i]
        if q:
            if ch == "`" and q == '"':
                i += 2
                continue
            if ch == q or ch == "\n":
                m[s:i + 1] = b"\x01" * (i + 1 - s)
                q = None
        elif ch in "\"'":
            q, s = ch, i
        i += 1
    return m


def args_of(t, i, multiline=False):
    """The argument tokens from t[i] to the end of the statement: quoted strings, (...) / @(...) groups, bare words."""
    toks, n = [], len(t)
    while i < n:
        ch = t[i]
        if ch in " \t," or (multiline and ch in "\r\n"):
            i += 1
            continue
        if ch in "\r\n;|})>{" or t.startswith("*>", i) or t.startswith("2>", i):
            break
        if ch in "\"'":
            j = i + 1
            while j < n and t[j] != ch:
                j += 2 if (ch == '"' and t[j] == "`") else 1
            toks.append(t[i:j + 1])
            i = j + 1
            continue
        if ch == "(" or t.startswith("@(", i):
            j = close_of(t, i + (1 if ch == "@" else 0), "(", ")")
            toks.append(t[i:j])
            i = j
            continue
        j = i
        while j < n and t[j] not in " \t,;|(){}\"'\r\n":
            j += 1
        if j == i:
            i += 1
            continue
        toks.append(t[i:j])
        i = j
    return toks


def lookup(env, name, idx):
    v = env.get(name.lower())
    if v is None:
        return None
    if idx is not None:
        return v[int(idx)] if isinstance(v, list) and int(idx) < len(v) else None
    return v


def flat(v):
    return " ".join(flat(x) for x in v) if isinstance(v, list) else str(v)


def expand_dq(s, env):
    def rep(m):
        if m.group(1):
            v = lookup(env, m.group(1), m.group(2))
        elif m.group(3):
            v = lookup(env, m.group(3), None)
        else:
            v = lookup(env, m.group(4), None)          # "$j[0]" is $j and then the text [0]
            if v is not None and m.group(5) is not None:
                return flat(v) + "[" + m.group(5) + "]"
        return m.group(0) if v is None else flat(v)
    return VARREF.sub(rep, s)


def val(tok, env):
    if not tok:
        return ""
    if tok[0] == '"':
        return expand_dq(tok[1:-1], env).replace("`", "")
    if tok[0] == "'":
        return tok[1:-1]
    if tok.startswith("@(") or tok.startswith("("):
        inner = tok[2:-1] if tok[0] == "@" else tok[1:-1]
        parts = args_of(inner, 0, multiline=True)
        if tok[0] == "(" and parts and not re.match(r"[\"'$@(\d-]", parts[0]):
            return tok                                   # a command, like (Pick $P "Sapling Idle*")
        return [val(p, env) for p in parts]
    m = BARE.fullmatch(tok)
    if m:
        v = lookup(env, m.group(1), m.group(2))
        return tok if v is None else v
    return tok


def quote(v):
    if isinstance(v, list):
        return "@(" + ", ".join(quote(x) for x in v) + ")"
    return '"' + str(v).replace('"', "'") + '"'


def expand_text(t, env):
    out, i, n = [], 0, len(t)
    while i < n:
        ch = t[i]
        if ch == '"':
            j = i + 1
            while j < n and t[j] != '"' and t[j] != "\n":
                j += 2 if t[j] == "`" else 1
            out.append('"' + expand_dq(t[i + 1:j], env) + '"')
            i = j + 1
            continue
        if ch == "'":
            j = t.find("'", i + 1)
            j = n - 1 if j < 0 else j
            out.append(t[i:j + 1])
            i = j + 1
            continue
        if ch == "$" or (ch == "@" and (i == 0 or t[i - 1] in " \t(,")):   # $name, and @name (splatting: & python @cmd)
            m = BARE.match("$" + t[i + 1:i + 80]) if ch == "@" else BARE.match(t, i)
            end = (i + m.end()) if (m and ch == "@") else (m.end() if m else 0)
            if m and not t.startswith(".", end) and not t.startswith("(", i + 1):
                v = lookup(env, m.group(1), m.group(2))
                if v is not None:
                    out.append(" ".join(quote(x) for x in v) if ch == "@" and isinstance(v, list) else quote(v))
                    i = end
                    continue
        out.append(ch)
        i += 1
    return "".join(out)


def blank(t, a, b):
    return t[:a] + re.sub(r"[^\n]", " ", t[a:b]) + t[b:]


def as_int(v):
    try:
        return int(str(v).strip())
    except ValueError:
        return None


def direct_items(text, env):
    """The commands written out in these lines (variables expanded): mattes, cuts, script steps, cooks."""
    items = []
    for line in text.split("\n"):
        if not line.strip() or SKIP_LINE.search(line):
            continue
        x = expand_text(line, env)
        found = []
        for m in RX_MATTE.finditer(x):
            a = [val(k, env) for k in args_of(x, m.end())]
            if len(a) >= 4 and as_int(a[2]) is not None and as_int(a[3]) is not None:
                found.append((m.start(), {"kind": "matte", "video": flat(a[0]), "out": norm(flat(a[1])),
                                          "first": as_int(a[2]), "last": as_int(a[3])}))
        for m in RX_CUT.finditer(x):
            a = [flat(val(k, env)) for k in args_of(x, m.end())]
            if a and a[0].lower().endswith(".json"):
                only = a[a.index("--only") + 1] if "--only" in a and a.index("--only") + 1 < len(a) else ""
                found.append((m.start(), {"kind": "cut", "spec": norm(a[0]), "only": only}))
        for m in RX_PY.finditer(x):
            name = m.group(1).lower()
            if "video_matte" in name or "video_sprite" in name:
                continue
            args = []
            for k in args_of(x, m.end()):
                v = flat(val(k, env))
                if not re.fullmatch(r"[\w][\w\-]*", v):
                    break
                args.append(v)
            found.append((m.start(), {"kind": "step", "script": name + ".py", "args": args}))
        for m in RX_COOK.finditer(x):
            found.append((m.start(), {"kind": "cook"}))
        items += [it for _, it in sorted(found, key=lambda f: f[0])]
    return items


def scan(t, env, funcs, depth=0):
    """Items in order, each (position, item); t has function bodies already blanked."""
    chunks = []
    if depth > 4:
        return chunks
    smask = string_mask(t)
    work = t
    # loops over a list: foreach ($x in 'a', 'b') { ... } and 'a', 'b' | ForEach-Object { ... $_ ... }
    loops = []
    for m in RX_FOREACH.finditer(t):
        if smask[m.start()]:
            continue
        close = close_of(t, m.start() + t[m.start():].index("("), "(", ")")
        coll = [val(k, env) for k in args_of(t, m.end())]
        brace = t.find("{", close - 1)
        if brace < 0:
            continue
        end = close_of(t, brace, "{", "}")
        loops.append((m.start(), end, m.group(1), coll, t[brace + 1:end - 1]))
    for m in RX_PIPE.finditer(t):
        if smask[m.start()]:
            continue
        lm = RX_LIST_BEFORE.search(t[:m.start()])
        if not lm:
            continue
        coll = [val(k, env) for k in args_of(lm.group(1), 0)]
        brace = m.end() - 1
        end = close_of(t, brace, "{", "}")
        loops.append((lm.start(1), end, "_", coll, t[brace + 1:end - 1]))
    loops.sort(key=lambda x: x[0])
    last_end = -1
    for start, end, var, coll, body in loops:
        if start < last_end:
            continue                                         # nested inside an earlier loop: handled by its own scan
        last_end = end
        work = blank(work, start, end)
        if len(coll) == 1 and isinstance(coll[0], list):
            coll = coll[0]
        if any(isinstance(c, str) and c.startswith("$") for c in coll) or not coll:
            continue                                         # a list we can't read (files found at run time): left out
        sub = []
        for k, c in enumerate(coll):
            e2 = dict(env)
            e2[var.lower()] = c
            sub += [it for _, its in scan(body, e2, funcs, depth + 1) for it in its]
        chunks.append((start, sub))
    # calls of the script's own functions
    smask = string_mask(work)
    calls = []
    for fname, (params, body, inline) in funcs.items():
        for m in re.finditer(r"(?:(?<=^)|(?<=[\s(;,{]))" + re.escape(fname) + r"(?=[ \t]+[^\s=|])", work, re.M):
            if smask[m.start()]:
                continue
            toks = args_of(work, m.end())
            end = m.end()
            if toks:
                last = toks[-1]
                end = work.index(last, end) + len(last)
            calls.append((m.start(), end, fname, toks))
    calls.sort(key=lambda x: x[0])
    for start, end, fname, toks in calls:
        params, body, inline = funcs[fname]
        work = blank(work, start, end)
        if inline is None:
            continue                                         # a check like Busy 'video_matte\.py|...': it runs nothing
        vals = [val(k, env) for k in toks]
        py = next((i for i, v in enumerate(vals) if isinstance(v, str) and re.fullmatch(r"[^|*?\s]*[\w\-]\.py", v.strip(), re.I)), None)
        if py is not None:                                   # (P 'garam-after-matte.py' 'spec'): the step itself
            name = os.path.basename(vals[py]).lower()
            args = [a for v in vals[py + 1:] for a in (v if isinstance(v, list) else [v]) if re.fullmatch(r"[\w][\w\-]*", str(a))]
            if "video_matte" not in name and "video_sprite" not in name:
                chunks.append((start, [{"kind": "step", "script": name, "args": args}]))
            continue
        if not inline:
            continue
        e2 = dict(env)
        for k, p in enumerate(params):
            e2[p.lower()] = vals[k] if k < len(vals) else ""
        chunks.append((start, [it for _, its in scan(body, e2, funcs, depth + 1) for it in its]))
    # what is left: the commands written out
    pos = 0
    for line in work.split("\n"):
        its = direct_items(line, env)
        if its:
            chunks.append((pos, its))
        pos += len(line) + 1
    chunks.sort(key=lambda c: c[0])
    return chunks


_plans = {}


# Python queues (the matte lanes, fila-recortes*.py, 2026-11-29): a script in build/video-cut that runs video_matte.py itself, one video
# after another, from its own matte("unit", video, "out", first, last) lines, from_list("unit", "x-after-matte.py") (that script's VIDEOS
# rows and D folder) and a json.load(...) list of {out, first, last}. Read with ast and regexes; nothing in it is ever run.
RX_PQ_FROM = re.compile(r'^\s*from_list\(\s*"[^"\n]*"\s*,\s*"([^"\n]+\.py)"\s*\)')
RX_PQ_MATTE = re.compile(r'^\s*matte\(\s*"[^"\n]*"\s*,\s*[^,\n]+,\s*"([^"\n]+)"\s*,\s*(\d+)\s*,\s*(\d+)')
RX_PQ_JSON = re.compile(r'json\.load\(\s*open\(\s*os\.path\.join\(\s*\w+\s*,\s*"([^"\n]+\.json)"')
RX_PQ_LOG = re.compile(r'(?m)^LOG\s*=\s*os\.path\.join\(\s*\w+\s*,\s*"([^"\n]+)"\s*\)')
RX_PQ_SUB = re.compile(r'subprocess\.run\(.*os\.path\.join\(\s*V\s*,\s*"([\w\-]+\.py)"\s*\)')   # a lane that runs another lane at its end
_pyconsts, _pyq = {}, {}


def py_consts(path):
    """The literal top-level constants of a Python script (VIDEOS, D, ...), read with ast, cached until the file changes."""
    try:
        mt = os.stat(path).st_mtime_ns
    except OSError:
        return {}
    c = _pyconsts.get(path)
    if c and c[0] == mt:
        return c[1]
    out = {}
    try:
        tree = ast.parse(open(path, encoding="utf-8", errors="replace").read())
        for node in tree.body:
            if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
                try:
                    out[node.targets[0].id] = ast.literal_eval(node.value)
                except (ValueError, TypeError, SyntaxError, RecursionError):
                    pass
    except (OSError, SyntaxError, ValueError):
        pass
    _pyconsts[path] = (mt, out)
    return out


def py_queue_text(path):
    """The text of a Python script in build/video-cut that runs mattes itself (a matte lane), else None. Cached until it changes."""
    if not path.lower().endswith(".py") or NC(os.path.dirname(path)) != NC(VC) or "after-matte" in os.path.basename(path).lower():
        return None
    try:
        mt = os.stat(path).st_mtime_ns
    except OSError:
        return None
    c = _pyq.get(path)
    if c and c[0] == mt:
        return c[1]
    try:
        t = open(path, "rb").read().decode("utf-8-sig", "replace").replace("\r", "")
    except OSError:
        t = ""
    lane = os.path.exists(os.path.splitext(path)[0] + ".status.json")      # a lane that writes its own list and states (fila-cortes-mc2.py)
    t = t if (lane or ("video_matte.py" in t and "subprocess" in t and (RX_PQ_JSON.search(t) or "def matte(" in t))) else None
    _pyq[path] = (mt, t)
    return t


_autoq = {}
_lane_scripts_now = set()   # the scripts running as queues at the last reading (a step record of one of them is not "ended")


def auto_lane_text(path):
    """A Python script in build/video-cut that calls video_matte.py itself (a list of videos and a loop: novos-34-fila.py, mc-34-fila.py,
    birolho-legs-r03.py, 2026-12-02) in a shape the line reader above can't read, else None. Only a real call counts (a string with
    video_matte.py inside a call), never a word in a comment or a docstring. Used for running scripts only (the user, 2026-12-02: "none of
    the newly added jobs appear in the list, it must auto update"): their list comes from a dry run (auto_lane_plan)."""
    if not path.lower().endswith(".py") or NC(os.path.dirname(path)) != NC(VC) or "after-matte" in os.path.basename(path).lower():
        return None
    try:
        mt = os.stat(path).st_mtime_ns
    except OSError:
        return None
    c = _autoq.get(path)
    if c and c[0] == mt:
        return c[1]
    t = None
    try:
        import ast
        src = open(path, "rb").read().decode("utf-8-sig", "replace")
        for node in ast.walk(ast.parse(src)):
            if isinstance(node, ast.Call) and any(isinstance(s, ast.Constant) and isinstance(s.value, str) and "video_matte" in s.value
                                                  for a in list(node.args) + [k.value for k in node.keywords] for s in ast.walk(a)):
                t = src.replace("\r", "")
                break
    except (OSError, SyntaxError, ValueError):
        t = None
    _autoq[path] = (mt, t)
    return t


AUTO_PLANS_DIR = os.path.join(ROOT, "build", "status-app", "plans")


def auto_lane_plan(path):
    """The mattes a running auto lane will make, in order, from a dry run of it (lane_plan.py, nothing run or changed), refreshed every 2
    minutes into build/status-app/plans/<lane>.plan.json; the lane's log from its LOG line."""
    text = auto_lane_text(path)
    if text is None:
        return None
    os.makedirs(AUTO_PLANS_DIR, exist_ok=True)
    pfile = os.path.join(AUTO_PLANS_DIR, os.path.splitext(os.path.basename(path))[0] + ".plan.json")
    if not os.path.exists(pfile) or time.time() - os.path.getmtime(pfile) > 120 or os.path.getmtime(pfile) < os.path.getmtime(path):
        try:
            import subprocess
            subprocess.run([sys.executable, "-I", os.path.join(HERE, "lane_plan.py"), path, pfile], cwd=ROOT, timeout=30,
                           capture_output=True, creationflags=0x08000000)
        except Exception:
            pass
        if os.path.exists(pfile) and time.time() - os.path.getmtime(pfile) > 120:
            os.utime(pfile)
    items = []
    pj = load_json(pfile)
    for i, it in enumerate(pj if isinstance(pj, list) else []):
        if isinstance(it, dict) and it.get("out") and isinstance(it.get("first"), int) and isinstance(it.get("last"), int):
            items.append({"kind": "matte", "out": norm(it["out"]), "first": it["first"], "last": it["last"], "pos": i, "group": -1})
    lm = RX_PQ_LOG.search(text) or re.search(r'(?m)^LOG\s*=\s*os\.path\.join\([^\n]*"([^"\n]+\.log)"\s*\)', text)
    return {"items": items, "groups": [], "log": norm(os.path.join(VC, os.path.basename(lm.group(1)))) if lm else None, "path": path}


def parse_py_queue(path, depth=0):
    """The plan of a matte lane, read fresh each time (the lists it reads live in other files)."""
    text = py_queue_text(path)
    if text is None:
        return auto_lane_plan(path)
    items = []

    def add(out, first, last, pos):
        items.append({"kind": "matte", "out": norm(out), "first": first, "last": last, "pos": pos, "group": -1})

    # <lane>.status.json beside it (fila-cortes-mc2.py): its own list with each job's state (it runs the first READY job, not the next)
    sj = load_json(os.path.splitext(path)[0] + ".status.json")
    if isinstance(sj, list):
        for i, it in enumerate(sj):
            if isinstance(it, dict) and it.get("script"):
                items.append({"kind": "step", "script": it["script"], "args": [str(a) for a in it.get("args") or []], "pos": i, "group": -1,
                              "lane_state": it.get("state") or "waiting"})
        lm = RX_PQ_LOG.search(text)
        return {"items": items, "groups": [], "log": norm(os.path.join(VC, lm.group(1))) if lm else None, "path": path}
    # <lane>.plan.json beside it (fila-mc.py: its whole list in order, Salazar's loop included): the list, not the lines; rebuilt by a
    # dry run of the lane (lane_plan.py) every 2 minutes, so what the lane reads from other files is never missed
    pfile = os.path.splitext(path)[0] + ".plan.json"
    if os.path.exists(pfile) and time.time() - os.path.getmtime(pfile) > 120:
        try:
            import subprocess
            subprocess.run([sys.executable, "-I", os.path.join(HERE, "lane_plan.py"), path, pfile], cwd=ROOT, timeout=30,
                           capture_output=True, creationflags=0x08000000)
        except Exception:
            pass
        if time.time() - os.path.getmtime(pfile) > 120:
            os.utime(pfile)                     # a failed dry run waits 2 minutes before the next try, the old list stays
    pj = load_json(pfile)
    if isinstance(pj, list):
        for i, it in enumerate(pj):
            if isinstance(it, dict) and it.get("out") and isinstance(it.get("first"), int) and isinstance(it.get("last"), int):
                add(it["out"], it["first"], it["last"], i)
    for pos, line in enumerate(text.split("\n")):
        if isinstance(pj, list) and not RX_PQ_SUB.search(line):
            continue
        m = RX_PQ_FROM.match(line)
        if m:
            c = py_consts(os.path.join(VC, m.group(1)))
            d = c.get("D")
            for row in c.get("VIDEOS") or []:
                if isinstance(d, str) and isinstance(row, (list, tuple)) and len(row) >= 3 and isinstance(row[2], int):
                    add(f"{d}/{row[1]}", 0, row[2], pos)
            continue
        m = RX_PQ_MATTE.match(line)
        if m:
            add(m.group(1), int(m.group(2)), int(m.group(3)), pos)
            continue
        m = RX_PQ_SUB.search(line)
        if m and depth < 2:                 # fila-metades.py ends by running fila-recortes.py: its list follows, the mattes not in ours
            sub = parse_py_queue(norm(os.path.join(VC, m.group(1))), depth + 1)
            for it in (sub or {}).get("items", []):
                if not any(same(it, x) for x in items):
                    items.append(dict(it, pos=pos))
            continue
        m = RX_PQ_JSON.search(line)
        if m:
            lst = load_json(os.path.join(VC, m.group(1)))
            for it in lst if isinstance(lst, list) else []:
                if isinstance(it, dict) and not it.get("dup") and it.get("out") and isinstance(it.get("first"), int) \
                        and isinstance(it.get("last"), int):
                    add(it["out"], it["first"], it["last"], pos)
    lm = RX_PQ_LOG.search(text)
    return {"items": items, "groups": [], "log": norm(os.path.join(VC, lm.group(1))) if lm else None, "path": path}


def step_mattes(it):
    """The mattes a unit's finishing script makes itself when a queue runs it whole ("all", "matte" or no word): its MATTES rows
    (name, first, last, ...) or VIDEOS rows (video, folder, last, ...) under its D folder, read with ast. The Radiant's step 24 of
    run_all.ps1 mattes its hover, walk up/down and recoil itself; they are listed before the step, so they are seen and saved."""
    if it["kind"] != "step" or not it["script"].lower().endswith("after-matte.py"):
        return []
    words = [a.lower() for a in it.get("args") or []]
    if words and not ({"all", "matte"} & set(words)):
        return []
    c = py_consts(os.path.join(VC, it["script"]))
    d = c.get("D")
    if not isinstance(d, str):
        return []
    out = []
    for row in c.get("MATTES") or []:
        if isinstance(row, (list, tuple)) and len(row) >= 3 and isinstance(row[0], str) and isinstance(row[1], int) and isinstance(row[2], int):
            out.append({"kind": "matte", "out": norm(f"{d}/{row[0]}"), "first": row[1], "last": row[2], "pos": it["pos"], "inside": it["script"]})
    if not out:
        for row in c.get("VIDEOS") or []:
            if isinstance(row, (list, tuple)) and len(row) >= 3 and isinstance(row[1], str) and isinstance(row[2], int):
                out.append({"kind": "matte", "out": norm(f"{d}/{row[1]}"), "first": 0, "last": row[2], "pos": it["pos"], "inside": it["script"]})
    return out


def parse_queue(path):
    """{'items': [...], 'groups': [(position, title)], 'log': path or None} of a queue script, cached until the file changes."""
    if path.lower().endswith(".py"):
        return parse_py_queue(path)
    try:
        mt = os.stat(path).st_mtime_ns
    except OSError:
        return None
    c = _plans.get(NC(path))
    if c and c[0] == mt:
        return c[1]
    try:
        raw = open(path, "rb").read().decode("utf-8-sig", "replace").replace("\r", "")
    except OSError:
        return None
    t = strip_comments(raw)
    funcs, top = {}, t
    for m in RX_FUNC.finditer(t):
        brace = m.end() - 1
        end = close_of(t, brace, "{", "}")
        body = t[brace + 1:end - 1]
        plist = m.group(3)
        if plist is None:
            pm = re.match(r"\s*param\s*\(([^)]*)\)", body, re.I)
            plist = pm.group(1) if pm else ""
            if pm:
                body = body[pm.end():]
        params = re.findall(r"\$(\w+)", plist or "")
        # inline: a function that runs a command (Matte, M, P, Step); None: a check (Busy, EarlierMatting, Pick) that runs nothing
        if re.search(r"(?i)Get-CimInstance|Get-Process|Get-ChildItem", body):
            inline = None
        else:
            inline = bool(re.search(r"(?i)video_matte|video_sprite|\.py\b|Cooker|cmd /c|python|\$Matte\b", body))
        funcs[m.group(1)] = (params, body, inline)
        top = blank(top, m.start(), end)
    env = {"psscriptroot": os.path.dirname(path)}
    for m in RX_ASSIGN.finditer(top):
        name, i = m.group(1), m.end()
        rest = top[i:]
        if rest.startswith("@(") or rest.startswith("("):
            expr = top[i:close_of(top, i + (1 if rest[0] == "@" else 0), "(", ")")]
            v = val(expr, env)
        else:
            toks = args_of(top, i)
            if len(toks) == 1 and re.match(r"[\"'$\d]", toks[0]):
                v = val(toks[0], env)
            elif len(toks) > 1 and all(k[0] in "\"'" for k in toks):
                v = [val(k, env) for k in toks]
            else:
                continue
        if isinstance(v, str) and v.startswith("$") and BARE.fullmatch(v):
            continue
        env[name.lower()] = v
    items = []
    for pos, its in scan(top, env, funcs):
        for it in its:
            it["pos"] = pos
            items += step_mattes(it)
            items.append(it)
    groups = [(m.start(), val(m.group(1), env)) for m in RX_NAME.finditer(top)]
    for it in items:   # run_all.ps1: the step (@{ Name = ... }) each command belongs to, for -From N
        it["group"] = max((g for g, (gpos, _) in enumerate(groups) if gpos <= it["pos"]), default=-1)
    log = env.get("log") if isinstance(env.get("log"), str) else None
    if not log:   # the extra-mattes scripts: the log their Out-File lines write
        for m in re.finditer(r"(?i)Out-File[^\n]*?(\"[^\"\n]+\.log\"|\$\w+)", top):
            v = flat(val(m.group(1), env))
            if v.lower().endswith(".log"):
                log = v
                break
    if not log:
        stem = os.path.splitext(os.path.basename(path))[0]
        log = next((c for c in (os.path.join(VC, stem + "-log.txt"), os.path.join(VC, stem + ".log")) if os.path.isfile(c)), None)
    plan = {"items": items, "groups": groups, "log": norm(log) if log else None, "path": path}
    _plans[NC(path)] = (mt, plan)
    return plan


# ------------------------------------------------------------------------------------------------------------------- jobs
RX_P_MATTE = re.compile(r"(?i)_?video_matte(?:_now)?\.py[\"']?\s+(\"[^\"]*\"|\S+)\s+(\"[^\"]*\"|\S+)\s+(\d+)\s+(\d+)")
RX_P_CUT = re.compile(r"(?i)video_sprite\.py[\"']?\s+(\"[^\"]*\"|\S+)")
RX_P_ONLY = re.compile(r"--only\s+(\"[^\"]*\"|\S+)")
RX_P_PY = re.compile(r"(?i)(\"[^\"]*\.py\"|[^\s\"]+\.py)(?=[\s\"]|$)(.*)$")
RX_P_PS1 = re.compile(r"(?i)(?:-File\s+|&\s*)(\"[^\"]+\.ps1\"|'[^']+\.ps1'|[^\s'\"]+\.ps1)")
RX_P_TEE = re.compile(r"(?i)Tee-Object\s+(?:-FilePath\s+)?('[^']+'|\"[^\"]+\"|\S+)")
RX_P_REDIRECT = re.compile(r">>\s*`?\\?\"?([^\"<>|`]+?\.log)")
QUEUE_SKIP = ("progresso", "build-", "capture-", "cine-progress")


def under_root(p):
    return p.startswith(NC(ROOT) + os.sep)


SCRATCH = os.path.join(os.environ.get("LOCALAPPDATA", r"C:\Users\evari\AppData\Local"), "Temp", "claude")
_found = {}


def find_script(rel):
    """Where a script named in a command line really is: the EmberEngineB folder, build/video-cut, or a Claude conversation's scratch
    folder (an agent's own script run from there, like garam_seams.py at 9:23 PM). Looked up once per name, again after 10 minutes."""
    if os.path.isabs(rel) and os.path.isfile(rel):
        return norm(rel)
    for c in (os.path.join(ROOT, rel), os.path.join(VC, rel)):
        if os.path.isfile(c):
            return norm(c)
    hit = _found.get(rel)
    if hit and time.time() - hit[1] < 600:
        return hit[0]
    import glob
    paths = glob.glob(os.path.join(SCRATCH, "*", "*", "scratchpad", os.path.basename(rel)))
    best = max(paths, key=os.path.getmtime) if paths else None
    _found[rel] = (norm(best) if best else None, time.time())
    return _found[rel][0]


_about = {}


def script_about(path):
    """What a script says it does: its docstring's first paragraph (Python) or its first comment lines (PowerShell), in its author's words."""
    if not path:
        return None
    try:
        mt = os.path.getmtime(path)
    except OSError:
        return None
    c = _about.get(path)
    if c and c[0] == mt:
        return c[1]
    text = None
    try:
        src = open(path, encoding="utf-8", errors="replace").read()
        if path.lower().endswith(".py"):
            doc = ast.get_docstring(ast.parse(src))
            text = doc.split("\n\n")[0] if doc else None
        else:
            lines = []
            for line in src.splitlines():
                if line.startswith("#"):
                    lines.append(line.lstrip("# ").rstrip())
                elif lines:
                    break
            text = " ".join(lines) or None
    except (OSError, SyntaxError, ValueError):
        text = None
    if text:
        text = re.sub(r"\s+", " ", text).strip()
        text = text if len(text) <= 300 else text[:297].rsplit(" ", 1)[0] + "…"
    _about[path] = (mt, text)
    return text


def classify(p):
    name, cmd = p["name"].lower(), p["cmd"] or ""
    if name == "cooker.exe":
        p["job"] = {"kind": "cook"}
        return
    if name == "cmd.exe":
        m = RX_P_REDIRECT.search(cmd)
        if m:
            p["redirect"] = norm(m.group(1))
        return
    if name in ("python.exe", "pythonw.exe"):
        if "status-app" in cmd.lower():
            return
        m = RX_P_MATTE.search(cmd)
        if m:
            crop = re.search(r"--crop\s+\"?(\d+,\d+,\d+,\d+)", cmd)
            p["job"] = {"kind": "matte", "video": m.group(1).strip('"'), "out": norm(m.group(2)), "first": int(m.group(3)),
                        "last": int(m.group(4)), "crop": crop.group(1) if crop else None}
            return
        m = RX_P_CUT.search(cmd)
        if m:
            o = RX_P_ONLY.search(cmd)
            p["job"] = {"kind": "cut", "spec": norm(m.group(1)), "only": o.group(1).strip('"') if o else ""}
            return
        m = RX_P_PY.search(cmd)
        if m and under_root(norm(m.group(1))) and (py_queue_text(norm(m.group(1))) is not None or
                                                   (auto_lane_plan(norm(m.group(1))) or {}).get("items")):
            p["queue"] = norm(m.group(1))                     # a matte lane: a queue, its mattes are its jobs
            return
        if m:
            raw = m.group(1).strip('"')
            path = find_script(raw)
            if not (under_root(norm(raw)) or path):
                return
            args = []
            for a in m.group(2).split():
                if a.startswith("-") or ">" in a or not re.fullmatch(r"[\w][\w\-]*", a):
                    break
                args.append(a)
            p["job"] = {"kind": "step", "script": os.path.basename(norm(raw)), "args": args, "path": path,
                        "outside": not (path and under_root(path))}
        return
    if name in ("powershell.exe", "pwsh.exe"):
        m = RX_P_PS1.search(cmd)
        if not m:
            return
        s = m.group(1).strip('"').strip("'")
        cands = [s] if os.path.isabs(s) else [os.path.join(ROOT, s), os.path.join(VC, s)]
        for c in cands:
            c = norm(c)
            if under_root(c) and os.path.isfile(c) and not os.path.basename(c).startswith(QUEUE_SKIP):
                p["queue"] = c
                tee = RX_P_TEE.search(cmd)
                if tee:
                    p["qlog"] = norm(tee.group(1))
                return


def same(a, b):
    """The same piece of work (a plan item and a running job, or two plan items)."""
    if a["kind"] != b["kind"]:
        return False
    if a["kind"] == "matte":
        return a["out"] == b["out"] and not (a["last"] < b["first"] or b["last"] < a["first"])
    if a["kind"] == "cut":
        return a["spec"] == b["spec"] and (a.get("only") or "") == (b.get("only") or "")
    if a["kind"] == "step":
        return a["script"].lower() == b["script"].lower() and [x.lower() for x in a["args"][:1]] == [x.lower() for x in b["args"][:1]]
    return True


def describe_item(it, now_words=False):
    """(unit, what) of a plan item or a job, in plain words."""
    k = it["kind"]
    if k == "matte":
        unit, anim = matte_names(it["out"])
        return unit, (anim + " — matte" if anim else "matte")
    if k == "cut":
        v = version_of(it["spec"])
        return unit_of_spec(it["spec"]), (f"cutting the {v} version" if now_words else f"cut the {v} version")
    if k == "step":
        return step_words(it["script"], it["args"], STEP_NOW if now_words else STEP_TODO)
    return None, ("packing the sprites into the game (cook)" if now_words else "pack the sprites into the game (cook)")


def matte_speed_from_logs(job, logs, now):
    tailname = os.sep.join(job["out"].split(os.sep)[-2:])
    best = None
    for lp in logs:
        if not lp:
            continue
        text, mt = tail(lp, 16384)
        if not text or mt is None or now - mt > 86400:      # a log held open by its writer can show an old time: a day is the limit
            continue
        for m in re.finditer(r"(?m)^(.*?): frame (\d+) \((\d+) done, ([\d.]+) s a frame\)", text):
            if NC(os.path.normpath(m.group(1).strip())).endswith(tailname):
                best = float(m.group(4))
    return best


def matte_job(p, all_mattes, logs, now):
    j = p["job"]
    total = j["last"] - j["first"] + 1
    done, times = frames_in(j["out"], j["first"], j["last"], fresh=True)
    start = p["start"] or 0
    recent = [t for t in times if t >= start - 1]
    speed, newest = None, (times[-1] if times else None)
    if len(recent) >= 6:
        k = min(len(recent), 21)
        speed = (recent[-1] - recent[-k]) / (k - 1)
    if speed is None:
        speed = matte_speed_from_logs(j, logs, now)
    unit, anim = matte_names(j["out"])
    card = {"kind": "matte", "unit": unit, "what": cap(anim) if anim else "Matte",
            "action": "Matte: cutting the figure out of the video", "done": done, "total": total, "label": "frames",
            "facts": [], "started": clock(p["start"], now), "warn": None, "speed": speed}
    waiting_for = [q for q in all_mattes if q is not p and (q["start"] or 0) < start]
    if not recent and waiting_for and done < total:
        card["action"] = "Matte: waiting for the matte before it to finish"
        card["state"] = "waiting"
    elif not recent and now - start < 300:
        card["action"] = "Matte: starting up"
    if speed:
        card["facts"].append(["Speed", f"{speed:.1f} s a frame", "measured"])
        if done < total and recent:
            fin = (newest or now) + (total - done) * speed
            card["facts"].append(["Done at about", clock(fin, now), "in " + span(fin - now)])
            card["finish"] = fin
    elif done < total:
        card["facts"].append(["Speed", "not measured yet", ""])
    if recent and newest and done < total and now - newest > max(600, 10 * (speed or 0)):
        card["warn"] = f"No new frame since {clock(newest, now)}."
    card["pct"] = round(100 * done / total) if total else 0
    return card


_cutwrites = {}   # running cut process id -> {output folder: the distinct times its newest frame was written since the cut started}


def cut_job(p, now):
    j = p["job"]
    spec = load_json(j["spec"]) or {}
    only = set(filter(None, j["only"].split(",")))
    clips = [c for c in spec.get("clips", []) if isinstance(c, dict) and (not only or c.get("clip") in only)]
    here = os.path.dirname(j["spec"])
    start = p["start"] or 0
    # a clip listed twice in a spec (Vespera's cut.json: special2, hit2, hit3, death2) is cut twice into the same folder, so "its folder was
    # written" cannot say how far the cut is (the user, 2026-11-29: "Vespera is done and the lane stoped" when it was not). A cut goes
    # through its list in order: how many parts are done is the largest count whose folders were all written since the cut started, with
    # each folder's last write in the same order as its last place in the list.
    occ = [os.path.join(here, f"{c.get('clip')}-{c.get('version', spec.get('version', ''))}") for c in clips]
    writes = {}
    for od in occ:
        if od not in writes:
            t = newest_png(od)
            writes[od] = t if t is not None and t >= start - 1 else None
    written = {od for od, t in writes.items() if t is not None}
    best, best_t = 0, []
    for n in range(len(occ), 0, -1):
        seen = occ[:n]
        if any(writes[od] is None for od in seen) or not written <= set(seen):
            continue
        last = {}
        for i, od in enumerate(seen):
            last[od] = i
        times = [writes[od] for od, _ in sorted(last.items(), key=lambda kv: kv[1])]
        if all(times[i] <= times[i + 1] + 1 for i in range(len(times) - 1)):
            best, best_t = n, times
            break
    parts = [(c.get("clip"), i < best) for i, c in enumerate(clips)]
    done_t = best_t
    done = sum(1 for _, ok in parts if ok)
    total = len(parts)
    cur = next((name for name, ok in parts if not ok), None)
    v = version_of(j["spec"])
    card = {"kind": "cut", "unit": unit_of_spec(j["spec"]), "what": f"Cutting the {v} version",
            "action": "Cut: making the game's sprites", "done": done, "total": total, "label": "parts", "facts": [],
            "started": clock(p["start"], now), "warn": None}
    if cur:
        part = CLIPS.get(cur, titled(cur).lower())
        # a part writes all its frames at once when it ends (Neera's idle, 2026-11-29: ~5 min of work, then its 64-144 frames in
        # 10 s), so the time on the part is what moves meanwhile
        since = max(done_t) if done_t else start
        card["now"] = f"Part {done + 1} of {total}: {part}, on it for {span(now - since)} (its frames are written all at once when it ends)"
        card["short"] = f"cutting the {v} version, part {done + 1} of {total} ({part})"
    elif total:
        card["now"] = "Every part is cut; writing the results"
    if done and done < total:
        pace = (max(done_t) - start) / done
        fin = start + pace * total
        card["facts"].append(["Pace", f"{span(pace)} a part", "measured"])
        card["facts"].append(["Done at about", clock(fin, now), "in " + span(fin - now)])
        card["finish"] = fin
    card["pct"] = round(100 * done / total) if total else 0
    return card


def cut_with_copy(p, jobs, now):
    """A cut job's card; a High (Alta) cut whose parts are all done goes on to its Cinematic copy as a job under it (video_sprite.py runs
    quality_copies.py, then itself on cut-cine-media.json): that copy's parts, pace and finish time, not "every part is cut" (the user,
    2026-11-29: "done and stuck", and Vespera's card frozen on it while its copy cut part after part)."""
    card = cut_job(p, now)
    kids = [k for k in jobs if k.get("jobparent") is p]
    if not (kids and card.get("total") and card.get("done") == card.get("total")):
        return card
    mv = version_of(p["job"]["spec"])
    head = f"{mv} version done ({card['total']} parts). "
    subcut = [kd for kd in kids if kd["job"]["kind"] == "cut"]
    if subcut:
        sub = cut_job(subcut[-1], now)
        sv = version_of(subcut[-1]["job"]["spec"])
        card["what"] = f"Cutting the {mv} version, then its {sv} copy"
        card["now"] = head + f"Now the {sv} copy: " + (sub.get("now") or "starting")
        card.update({x: sub[x] for x in ("done", "total", "label", "pct") if x in sub})
        card["facts"] = sub["facts"]
        card["short"] = f"{mv} version done; {sv} copy, " + (sub.get("short") or "writing the results").replace(f"cutting the {sv} version, ", "")
        card.pop("finish", None)
        if sub.get("finish"):
            card["finish"] = sub["finish"]
    else:
        card["now"] = head + "Now " + describe_item(kids[-1]["job"], now_words=True)[1]
        card["short"] = f"{mv} version done; preparing its copies"
    return card


LOG_WORDS = [(r"(?i)esperando:? outro corte", "waiting while another cut runs"), (r"(?i)esperando:? outro recorte", "waiting while another matte runs"),
             (r"(?i)esperando", "waiting"), (r"(?i)^start\b", "started"), (r"(?i)^done\b", "finished")]


def step_log(script, now):
    """The last line of a step's own log (build/video-cut/<name>.log or <name>-log.txt), in plain words where it says a known thing."""
    stem = os.path.splitext(os.path.basename(script))[0]
    # radiant-r-after-matte.py writes radiant-r.log (the app said "its log says nothing", 2026-12-03): the name without -after-matte too
    short = re.sub(r"-after-matte$", "", stem)
    for c in (os.path.join(VC, stem + ".log"), os.path.join(VC, stem + "-log.txt"), os.path.join(VC, short + ".log")):
        text, mt = tail(c, 4096)
        if mt is None:
            continue
        line = last_line(text)
        if not line:
            return None
        body = re.sub(r"^\d{1,2}:\d\d(:\d\d)?\s*[AP]M\s*", "", line)
        for rx, w in LOG_WORDS:
            if re.search(rx, body):
                body = f"{w} ({body})" if w not in body else body
                break
        return {"at": clock(mt, now), "text": body[:200]}
    return None


def lane_tries(plan, job, now):
    """A lane step tried again after a failure (fila-cortes-mc2.py: up to 5 tries a minute apart, each from the step's start): which try
    this is and when the last one failed, read from the lane's own list and log (Salazar V2, 2026-11-30: its 4 cuts were done at 3:00 PM,
    the next step failed, and the second try cut them all again while the card said only "Cutting the sprites")."""
    if not plan or not plan.get("log") or not plan.get("path"):
        return None
    rows = load_json(os.path.splitext(plan["path"])[0] + ".status.json")
    name = next((r.get("name") for r in rows or [] if isinstance(r, dict) and r.get("script") == job.get("script")
                 and [str(a) for a in r.get("args") or []] == [str(a) for a in job.get("args") or []]), None)
    if not name:
        return None
    text, _ = tail(plan["log"], 200000)
    lines = (text or "").split("\n")
    starts = [i for i, l in enumerate(lines) if f" start {name}: " in l]
    if not starts:
        return None
    fails = [l for l in lines[starts[-1]:] if f" failed {name} (" in l]
    if not fails:
        return None
    m = re.match(r"\s*0?(\d{1,2}:\d\d)(?::\d\d)?\s*([AP]M)", fails[-1])
    code = re.search(r"\(exit (-?\d+)\)", fails[-1])
    return ["Try", f"{len(fails) + 1} of 5",
            f"the last try failed at {m.group(1) + ' ' + m.group(2) if m else '?'}" + (f" (exit {code.group(1)})" if code else "")
            + "; the lane started the step again from its beginning"]


def step_cuts_words(kid_specs, start, now):
    """The versions a step already cut while it runs: each spec of the set whose result file was written after the step started (each
    cut writes its result when it ends). A one-part cut shows "0 of 1" until it ends, so these are what visibly moves (the user,
    2026-11-29: "that fucking horse is still on zero since forever")."""
    if not kid_specs or not start:
        return None
    d = os.path.dirname(kid_specs[0])
    rows = []
    for f in VERSIONS:                  # the set's own versions: cut.json, cut-64-media.json, cut-36-media.json, cut-cine-media.json
        sp = norm(os.path.join(d, f))
        spec = load_json(sp)
        if sp in kid_specs or not isinstance(spec, dict):
            continue
        try:
            mt = os.path.getmtime(os.path.join(d, spec.get("result", "cut-result.json")))
        except OSError:
            continue
        if mt >= start:
            rows.append((mt, sp))
    if not rows:
        return None
    rows.sort()
    return "Done so far: " + ", ".join(f"{version_of(sp)} at {clock(mt, now)}" for mt, sp in rows)


def simple_job(p, now):
    unit, what = describe_item(p["job"], now_words=True)
    card = {"kind": p["job"]["kind"], "unit": unit or "Sprites", "what": cap(what),
            "action": "Cook: packing the game" if p["job"]["kind"] == "cook" else "Step", "facts": [],
            "started": clock(p["start"], now), "warn": None}
    if p["job"]["kind"] == "step":
        card["log"] = step_log(p["job"]["script"], now)
        card["about"] = script_about(p["job"].get("path"))
        if p["job"].get("outside"):
            card["action"] = "A conversation's own script"
            if not card["about"]:
                card["about"] = ("Its script is in no folder this page can read (another agent's own folder), so it can't say what it "
                                 "does; it is shown so nothing running is hidden.")
    return card


# ------------------------------------------------------------------------------------------------------------------- plans, live
_steps = {}


def steps_log(path):
    """run_all.ps1's log, read incrementally: {'done': {step numbers}, 'failed': n, 'current': n, 'all': bool, 'from': n}."""
    if not path:
        return None
    try:
        st = os.stat(path)
    except OSError:
        return None
    s = _steps.get(path)
    if not s or st.st_size < s["offset"]:
        s = {"offset": 0, "rest": "", "done": set(), "failed": None, "current": None, "all": False, "from": None, "seen": False}
        _steps[path] = s
    if st.st_size > s["offset"]:
        try:
            with open(path, "rb") as f:
                f.seek(s["offset"])
                b = f.read(st.st_size - s["offset"])
        except OSError:
            return s if s["seen"] else None
        s["offset"] += len(b)
        text = s["rest"] + b.replace(b"\x00", b"").decode("utf-8", "replace").replace("\r", "")
        lines = text.split("\n")
        s["rest"] = lines.pop()
        for line in lines:
            m = re.match(r"\s*PASSO (\d+) de \d+(.*)$", line)
            if m:
                s["seen"] = True
                s["current"] = int(m.group(1))
                if "PRONTO" in m.group(2):
                    s["done"].add(int(m.group(1)))
                elif int(m.group(1)) == 1:                         # a new run from the start: an old run's error is over
                    s.update(failed=None, all=False, done=set(), **{"from": None})
                continue
            m = re.match(r"\s*FALHOU: passo (\d+)\.", line)
            if m:
                s["failed"] = int(m.group(1))
                continue
            m = re.match(r"\s*Recome\S* no passo (\d+)", line)
            if m:                                                 # a new run from step N: an old run's error is over
                s.update(failed=None, all=False, done=set(), current=None)
                s["from"] = int(m.group(1))
            if re.match(r"\s*TUDO PRONTO", line):
                s["all"] = True
    return s if s["seen"] else None


def apply_steps(items, sts, sl, running):
    """Statuses from run_all.ps1's log: its finished steps are done, the failed one failed, the ones after it never ran."""
    upto = sl["failed"] or sl["current"] or 0
    for i, it in enumerate(items):
        g = it.get("group", -1) + 1
        if g <= 0 or sts[i] == "done":
            continue
        if sl["all"] or g in sl["done"]:
            sts[i] = "done"
        elif sl["from"] and g < sl["from"]:
            sts[i] = "done"
        elif g == sl["failed"]:
            sts[i] = "failed"
        elif g == upto and not running:
            sts[i] = "stopped"
        elif g > upto:
            sts[i] = "waiting"
    return sts


def lane_states(items, sts):
    """A lane that writes its own states (fila-cortes-mc2.py's status.json): those, not the order guessed from the list."""
    m = {"running": "now", "done": "done", "failed": "failed", "waiting": "waiting"}
    return [m.get(it["lane_state"], "waiting") if "lane_state" in it else st for it, st in zip(items, sts)]


def exit_names(text):
    """The steps a queue log says ended well: "exit spec 0", "exit neera prep 0"."""
    return {m.group(1).strip().lower() for m in re.finditer(r"(?im)^exit\s+(.+?)\s+0(?:\s|$)", text)}


def exited(it, names):
    a = "cook" if it["kind"] == "cook" else (it["args"][0].lower() if it.get("args") else "")
    return bool(a) and any(n == a or n.endswith(" " + a) or n.endswith("\\" + a) for n in names)


def row_status(items, mode, mine=(), start_at=0, exits=()):
    """Each plan item: done / now / waiting / stopped / unknown, from the frames on disk, the jobs this queue runs now and its log.
    mode: running (one of its jobs runs, or it waits its turn), idle (its window is open but its script ended), stopped, finished.
    A queue runs its list in order and ends at the first failure, so in an idle queue the steps after the first unfinished matte did
    not run, and the ones before it may or may not have (its window says): unknown."""
    n = len(items)
    if mode == "finished":
        return ["done"] * n, None
    cur = next((i for i, it in enumerate(items) if any(same(it, j["job"]) for j in mine)), None) if mine else None
    first_open = next((i for i, it in enumerate(items) if i >= start_at and it["kind"] == "matte" and it["count"] < it["total"]), None)
    sts = []
    for i, it in enumerate(items):
        complete = it["kind"] == "matte" and it["count"] >= it["total"]
        partial = it["kind"] == "matte" and 0 < it["count"] < it["total"]
        if i < start_at or complete:
            st = "done"
        elif cur is not None:
            st = "now" if i == cur else ("done" if i < cur and it["kind"] != "matte" else "waiting")
        elif mode == "idle":
            if first_open is None or i < first_open:
                st = "unknown"
            elif i == first_open:
                st = "stopped" if partial else "waiting"
            else:
                st = "waiting"
        else:
            if it["kind"] != "matte" and exits and exited(it, exits):
                st = "done"
            elif first_open is not None and i < first_open:
                st = "done"
            else:
                st = "stopped" if (partial and mode == "stopped") else "waiting"
        sts.append(st)
    return sts, cur


def item_view(it, st):
    unit, what = describe_item(it)
    v = {"unit": unit, "what": cap(what), "status": st}
    if it["kind"] == "matte":
        v["done"], v["total"] = it["count"], it["total"]
    return v


def unit_list(items):
    units = []
    for it in items:
        u = describe_item(it)[0]
        if u and u not in units:
            units.append(u)
    # "Carnivorous Plant and Sapling" (the finishing script) beside "Carnivorous Plant" and "Sapling" (their mattes): said once
    return [u for u in units if not (" and " in u and all(x in units for x in u.split(" and ")))]


def group_title(items):
    units = unit_list(items)
    mattes = [matte_names(it["out"])[1] for it in items if it["kind"] == "matte"]
    steps = []
    for it in items:
        if it["kind"] == "step":
            name = it["script"].lower()[:-3]
            if name in SPECIAL_SCRIPTS:
                steps.append(SPECIAL_SCRIPTS[name][1])
            elif it["script"].lower() in TOOLS:
                steps.append(TOOLS[it["script"].lower()])
            else:
                steps += [STEP_SHORT.get(a.lower(), a) for a in it["args"] if a.lower() != "both"] or ["finish everything"]
        elif it["kind"] == "cut":
            steps.append("cut " + version_of(it["spec"]))
        elif it["kind"] == "cook":
            steps.append("cook")
    bits = []
    if mattes:
        bits.append(("mattes: " if len(mattes) > 1 else "matte: ") + ", ".join(m or "?" for m in mattes))
    if steps:
        seen = []
        for s in steps:
            if s not in seen:
                seen.append(s)
        bits.append(("then " if mattes else "") + ", ".join(seen))
    title = " and ".join(units[:2]) + (" and more" if len(units) > 2 else "") if units else "Sprites"
    return title, cap("; ".join(bits))


def build_rows(plan, sts):
    items = plan["items"]
    groups = plan["groups"]
    if not groups:
        rows = []
        for it, st in zip(items, sts):
            v = item_view(it, st)
            rows.append({"title": v["unit"] or "Sprites", "sub": v["what"], "status": st, "done": v.get("done"), "total": v.get("total")})
        return rows
    rows = []
    for gi, (gpos, gname) in enumerate(groups):
        nxt = groups[gi + 1][0] if gi + 1 < len(groups) else 1 << 60
        idx = [i for i, it in enumerate(items) if gpos <= it["pos"] < nxt]
        if not idx:
            continue
        gitems = [items[i] for i in idx]
        gst = [sts[i] for i in idx]
        st = "now" if "now" in gst else "failed" if "failed" in gst else "done" if all(s == "done" for s in gst) \
            else "stopped" if "stopped" in gst else "unknown" if "unknown" in gst else "waiting"
        title, sub = group_title(gitems)
        fr = [items[i] for i in idx if items[i]["kind"] == "matte"]
        rows.append({"title": title, "sub": sub, "status": st, "original": flat(gname), "doneCount": gst.count("done"),
                     "count": len(gst), "items": [item_view(items[i], sts[i]) for i in idx],
                     "done": sum(x["count"] for x in fr) if fr else None, "total": sum(x["total"] for x in fr) if fr else None})
    return rows


def queue_name(plan):
    if os.path.basename(plan["path"]).lower() == "run_all.ps1":
        return "Main sprite queue"
    units = unit_list(plan["items"])
    if not units:
        units = [unit_of_script(plan["path"])]
    names = " and ".join(units[:2]) + (" and more" if len(units) > 2 else "")
    if plan["path"].lower().endswith(".py"):
        return f"{'Matte' if any(it['kind'] == 'matte' for it in plan['items']) else 'Cut'} lane ({names})"
    return names + " queue"


def line_time(line):
    t = re.search(r"(\d{4}-\d\d-\d\dT\d\d:\d\d:\d\d)", line or "")
    if not t:
        return None
    try:
        return datetime.strptime(t.group(1), "%Y-%m-%dT%H:%M:%S").timestamp()
    except ValueError:
        return None


def log_event(s, now):
    """One log line in plain words, or None when it says nothing a person needs (a tool's own output)."""
    s = s.strip()
    tt = line_time(s)
    when = clock(tt, now) if tt else ""
    at = f" at {when}" if when else ""
    low = s.lower()
    m = re.match(r"(?i)^(.*?): frame (\d+) \((\d+) done", s)
    if m:
        unit, anim = matte_names(norm(m.group(1)))
        return f"matting {unit}'s {anim or 'video'}, frame {m.group(2)}"
    m = re.match(r"^\[([^\]]+)\] passo (\d+)\.(\d+) de (\d+):\s*(.*)$", s)
    if m:
        cmd = m.group(5)
        job = None
        mm = RX_P_MATTE.search(cmd)
        if mm:
            unit, anim = matte_names(norm(mm.group(2)))
            job = f"{unit}'s {anim} matte"
        else:
            mp = RX_P_PY.search(cmd)
            if mp:
                args = [x for x in mp.group(2).split() if re.fullmatch(r"[\w][\w\-]*", x)]
                u, w = step_words(os.path.basename(mp.group(1)), args, STEP_TODO)
                job = f"{u}: {w}" if u else w
        hm = re.sub(r"(\d+:\d\d):\d\d", r"\1", m.group(1))
        return f"step {m.group(2)}, part {m.group(3)} of {m.group(4)} started at {hm}" + (f" ({job})" if job else "")
    m = re.match(r"\s*PASSO (\d+) de (\d+) PRONTO", s)
    if m:
        return f"finished step {m.group(1)} of {m.group(2)}"
    m = re.match(r"\s*PASSO (\d+) de (\d+)\s+(\S+ \S+)", s)
    if m:
        return f"started step {m.group(1)} of {m.group(2)} at {re.sub(r'(\d+:\d\d):\d\d', r'\1', m.group(3))}"
    m = re.match(r"\s*FALHOU: passo (\d+)\.(\d+)", s)
    if m:
        return f"an error stopped it in step {m.group(1)}"
    if low.startswith("tudo pronto") or "all done" in low:
        return "finished everything" + at
    if low.startswith("stopped") or "falhou" in low:
        return "stopped after a step failed" + (f" ({when})" if when else "")
    if "mattes done" in low:
        return "all its mattes were done" + at
    if low.startswith(("waiting", "queued")) or re.match(r"^\d\d:\d\d:\d\d waiting", low) or ("waiting" in low and tt and len(s) < 160):
        return "waiting for its turn" + (f" (since {when})" if when else "")
    m = re.match(r"(?i)^(start|exit)\s+(.+?)(?:\s+(-?\d+))?\s+\d{4}-", s)
    if m:
        what = m.group(2)
        if "\\" in what or "/" in what:
            u, a2 = matte_names(norm(os.path.join(VC, what.split()[0])))
            word = f"{u}'s {a2} matte"
        else:
            word = STEP_TODO.get(what.lower(), what)
        if m.group(1).lower() == "start":
            return f"started: {word}" + at
        return (f"finished: {word}" if m.group(3) in (None, "0") else f"failed: {word}") + at
    return None


def log_words(line, now, text=""):
    """What a queue log says last, in plain words: the newest line that means something."""
    lines = [x for x in (text or line).split("\n") if x.strip()][-400:]
    steps = [x for x in lines if re.match(r"^\s*(\[[^\]]+\] passo \d+\.\d+ de|PASSO \d+ de|FALHOU:|TUDO PRONTO)", x)]
    if steps:   # run_all.ps1: its own step lines speak; the tools' output between them does not
        lines = steps
    for s in reversed(lines[-60:]):
        w = log_event(s, now)
        if w:
            return w
    s = (line or "").strip()
    return (s[:120] + "…") if len(s) > 120 else s


# ------------------------------------------------------------------------------------------------------------------- the saved list
# The user, 2026-11-29: "eu criei esse app de lista para SALVAR tudo"; "cada dia perde tudo e fica só o que estiver no cache atual do
# chat"; "é para salvar tudo sempre nunca perder o tracking de nenhum trabalho programado essa lista so vai aumentar mais e mais"; and on
# the "stopped, work left" tile: "this should never be a thing nothing gets stoped at all".
# Every piece of work any queue script puts in line (any age, running or not) and every job seen running is kept in
# build/status-app/saved-list.json for good: an entry is never removed, it only moves between running, in line, still to do and done.
# The reader records every 30 s while it runs, page open or not. It writes only that file and its backup; it never starts, stops or
# changes a job.
SAVED_DIR = os.path.join(ROOT, "build", "status-app")
SAVED = os.path.join(SAVED_DIR, "saved-list.json")
RECORD_EVERY = 30.0
PAK = os.path.join(ROOT, "build", "sprites", "battle.pak")
_book = {"items": None, "dirty": False, "backup": 0.0, "path": SAVED}


def rel(p):
    try:
        return os.path.relpath(p, NC(ROOT))
    except ValueError:
        return p


def word_args(args):
    out = []
    for a in args or []:
        if a.startswith("-") or not re.fullmatch(r"[\w][\w\-]*", a):
            break
        out.append(a.lower())
    return out


def work_key(it, qfile=None, n=0, start=None):
    """One piece of work, the same whichever queue lists it: a matte by its folder and frames, a cut by its spec, a step by its script
    and words, a cook by its queue and place in it (or by when it ran, when no queue ran it)."""
    k = it["kind"]
    if k == "matte":
        return f"matte|{rel(it['out'])}|{it['first']}-{it['last']}"
    if k == "cut":
        return f"cut|{rel(it['spec'])}|{(it.get('only') or '').lower()}"
    if k == "step":
        return f"step|{it['script'].lower()}|{' '.join(word_args(it.get('args')))}"
    return f"cook|{rel(qfile)}|{n}" if qfile else f"cook|own|{int(start or 0)}"


def work_fields(it):
    """What an entry keeps of its work, to look for its traces on disk later."""
    k = it["kind"]
    if k == "matte":
        return {"kind": k, "out": it["out"], "first": it["first"], "last": it["last"]}
    if k == "cut":
        return {"kind": k, "spec": it["spec"], "only": it.get("only") or ""}
    if k == "step":
        return {"kind": k, "script": it["script"], "args": list(it.get("args") or [])}
    return {"kind": k}


def traces(w, after):
    """(done, when, frames done, frames in all) from what the work leaves on disk: every frame of a matte in its folder; a cut's result
    file written after `after`; the game's sprite pack written after `after` (a cook). A step leaves nothing this page can read."""
    k = w.get("kind")
    if k == "matte":
        total = w["last"] - w["first"] + 1
        c, times = frames_in(w["out"], w["first"], w["last"])
        return (total > 0 and c >= total), (times[-1] if times else None), c, total
    if k in ("cut", "cook"):
        if k == "cut":
            spec = load_json(w["spec"])
            name = spec.get("result", "cut-result.json") if isinstance(spec, dict) else "cut-result.json"
            res = os.path.join(os.path.dirname(w["spec"]), name)
        else:
            res = PAK
        try:
            mt = os.path.getmtime(res)
        except OSError:
            return False, None, None, None
        return (after is not None and mt > after), mt, None, None
    return False, None, None, None


def observe(obs, it, state, plan=None, n=0, why=None, added=None, start=None, t=None):
    """One sighting of a piece of work in this round: running, inline, done or todo."""
    key = work_key(it, plan["path"] if (plan and it["kind"] == "cook") else None, n, start)
    unit, what = describe_item(it)
    g = it.get("group", -1)
    label = flat(plan["groups"][g][1]) if plan and plan.get("groups") and 0 <= g < len(plan["groups"]) else None
    o = {"state": state, "t": t, "why": why, "queue": queue_name(plan) if plan else None, "file": rel(plan["path"]) if plan else None,
         "unit": unit, "what": cap(what), "w": work_fields(it), "start": start, "added": added,
         "label": label if isinstance(label, str) and label.strip() else None}    # the queue's own name for the step (run_all.ps1)
    if it["kind"] == "matte" and it.get("total"):
        o["count"], o["total"] = it.get("count"), it["total"]
    obs.setdefault(key, []).append(o)


def book_load():
    if _book["items"] is not None:
        return
    items = {}
    for p in (_book["path"], _book["path"][:-5] + "-backup.json"):
        try:
            with open(p, encoding="utf-8") as f:
                d = json.load(f)
            items = {e["key"]: e for e in d.get("items", []) if isinstance(e, dict) and e.get("key")}
            break
        except (OSError, ValueError, AttributeError):
            continue
    _book["items"] = items


def book_save(now):
    """Write the list when it changed: merged with the file first (an entry another copy of the reader saved is kept, never dropped),
    then a new file put in place in one move, so a crash never leaves half a list. A copy of the last list is kept as the backup, hourly."""
    if not _book["dirty"]:
        return
    path = _book["path"]
    items = _book["items"]
    try:
        os.makedirs(os.path.dirname(path), exist_ok=True)
        if os.path.exists(path) and os.path.getsize(path) > 0:
            try:
                with open(path, encoding="utf-8") as f:
                    disk = json.load(f)
            except (OSError, ValueError):
                return                                       # the file can't be read right now: write nothing, try again next round
            for e in disk.get("items", []) if isinstance(disk, dict) else []:
                if isinstance(e, dict) and e.get("key") and e["key"] not in items:
                    items[e["key"]] = e
            if now - _book["backup"] >= 3600:
                shutil.copyfile(path, path[:-5] + "-backup.json")
                _book["backup"] = now
        rows = sorted(items.values(), key=lambda e: (e.get("added") or 0, e["key"]))
        head = {"about": "EmberEngineB background work: every job ever put in line or seen running, kept for good (tools/status-app).",
                "saved": datetime.fromtimestamp(now).strftime("%Y-%m-%d %I:%M:%S %p"), "count": len(rows)}
        body = json.dumps(head, ensure_ascii=False)[:-1] + ', "items": [\n' + \
            ",\n".join(json.dumps(e, ensure_ascii=False, sort_keys=True) for e in rows) + "\n]}\n"
        tmp = path + ".tmp"
        with open(tmp, "w", encoding="utf-8") as f:
            f.write(body)
        os.replace(tmp, path)
        _book["dirty"] = False
    except OSError:
        traceback.print_exc()                                # kept as changed: written on the next round


def book_update(obs, now, boot):
    """Fold this round's sightings into the saved list. Running or in line anywhere wins; then done, when something shows it was done
    after it was last put in line (a queue that got past it, every matte frame on disk, a newer cut result or sprite pack); else it is
    still to do. Nothing ever leaves the list."""
    book_load()
    items = _book["items"]
    for key in set(obs) | set(items):
        o = obs.get(key, [])
        e = items.get(key)
        before = json.dumps(e, sort_keys=True) if e else None
        if e is None:
            e = {"key": key, "kind": o[0]["w"]["kind"], "w": o[0]["w"], "added": min((x["added"] or now) for x in o),
                 "state": None, "history": []}
            items[key] = e
        prev = e.get("state")
        if o:
            e["unit"] = next((x["unit"] for x in o if x["unit"]), e.get("unit"))
            e["what"] = o[0]["what"]
            e["w"] = o[0]["w"]
            e["added"] = min([e.get("added") or now] + [x["added"] for x in o if x["added"]])
            for field, name in (("queues", "queue"), ("files", "file"), ("labels", "label")):
                have = e.setdefault(field, [])
                for x in o:
                    if x[name] and x[name] not in have:
                        have.append(x[name])
            cnt = next((x for x in o if x.get("total")), None)
            if cnt:
                e["count"], e["total"] = cnt["count"], cnt["total"]
        states = {x["state"] for x in o}
        new, why, where = prev, e.get("why"), None
        if "running" in states:
            x = next(x for x in o if x["state"] == "running")
            new, why, where = "running", None, x["queue"]
            if prev != "running":
                e["runStart"] = x["start"] or now
            e["lastRun"] = now
            e["own"] = not any(y["queue"] for y in o if y["state"] == "running")
        elif "inline" in states:
            new, why, where = "inline", None, next(x["queue"] for x in o if x["state"] == "inline")
        elif e.get("kind") == "step" and os.path.basename(str((e.get("w") or {}).get("script") or "")).lower() in _lane_scripts_now:
            # a step that is now read as a queue (novos-34-fila.py, 2026-12-02: its mattes listed one by one) still runs: never "ended"
            new, why, where = "running", None, "its own queue (its mattes are listed one by one)"
            e["lastRun"] = now
        else:
            todo = [x for x in o if x["state"] == "todo"]
            done = [x for x in o if x["state"] == "done"]
            after = max((x["added"] for x in todo if x["added"]), default=None)
            since = after if after is not None else (e.get("runStart") if prev == "running" else e.get("added"))
            ok, when, c, tot = traces(e.get("w") or {}, since)
            if c is not None:
                e["count"], e["total"] = c, tot
            cands = [x["t"] for x in done if x["t"]]       # a finished queue's last word: done by then
            if prev == "done" and e.get("doneAt"):
                cands.append(e["doneAt"])
            if ok and when:
                cands.append(when)
            live_done = False
            if not cands and any(x["t"] is None for x in done):   # done in a queue open now, with no time on disk
                if prev in ("running", "inline"):
                    cands.append(now)                        # seen finishing now
                else:
                    live_done = True                         # already done when first seen: when is not known
            best = max(cands) if cands else None
            if ok and when and e["kind"] == "matte":         # every frame is there: done when the last one was written, and a queue
                best, after = when, None                     # written later skips it
            unknown_time = prev == "done" and not e.get("doneAt") and e.get("doneSeen") and not (ok and e["kind"] == "matte")
            if unknown_time and (after is None or e["doneSeen"] >= after):
                new, why = "done", None                      # done, when not known: a later log time is not its time
            elif best and (after is None or best >= after):
                new, why = "done", None
                e["doneAt"] = best
            elif live_done:
                new, why = "done", None
                e["doneAt"] = None
                e["doneSeen"] = e.get("doneSeen") or now
            # not running, not in line in any open queue, nothing shows it done: its queue ended (the user, 2026-11-29: "atualiza essa
            # merda" on the stale "Still to do" lines): kept in the list as ended, with why, never as work still waiting
            elif todo:
                new, why = "ended", max(todo, key=lambda x: x["added"] or 0)["why"]
            elif prev == "running":                          # seen running, gone now, and no queue tells how it ended
                ran = {"from": e.get("runStart"), "to": e.get("lastRun")}
                new, why = "ended", dict(ran, code="ranUnfinished" if e["kind"] in ("matte", "cut") else "ended", own=e.get("own", False))
            elif prev == "inline":
                new, why = "ended", {"code": "queueGone"}
            elif prev in (None, "todo"):
                new, why = "ended", why if prev == "todo" and why else {"code": "noWord"}
        e["state"], e["why"], e["where"] = new, why, where
        if new != prev:
            e.setdefault("history", []).append([round(now), new])
            del e["history"][:-40]
            e["since"] = now
        if before != json.dumps(e, sort_keys=True):
            _book["dirty"] = True


def why_words(e, now, boot):
    w = e.get("why") or {}
    code = w.get("code")
    if code == "queueEnded":
        s = f"its queue ended before this, {clock(w.get('at'), now)}" if w.get("at") else "its queue ended before this"
        if boot and w.get("at") and boot - 12 * 3600 < w["at"] < boot:
            s += f" (the PC restarted after that, at {clock(boot, now)})"
        return s
    if code == "listEnded":
        return f"the {w.get('queue') or 'queue'}'s list ended before this; its own window says why"
    if code == "error":
        return f"its step hit an error in the {w.get('queue') or 'queue'}"
    if code == "unfinished":
        return "it didn't finish, and nothing is running it"
    if code == "noLog":
        return "its queue's log isn't there, so nothing shows it ran"
    if code == "ranUnfinished":
        return f"it ran {clock(w.get('from'), now)} to {clock(w.get('to'), now)} and didn't finish"
    if code == "ended":
        return f"ran {clock(w.get('from'), now)} to {clock(w.get('to'), now)}" + (", started on its own (not from a queue)" if w.get("own") else "")
    if code == "queueGone":
        return "its queue's file is gone, and nothing shows it was done"
    return "nothing shows it was done"


def saved_view(now, boot):
    out, counts = [], {"running": 0, "inline": 0, "done": 0}
    for e in (_book["items"] or {}).values():
        st = e.get("state") or "ended"
        st = "ended" if st == "todo" else st
        group = "done" if st in ("done", "ended") else st if st in counts else "done"
        counts[group] += 1
        if st == "running":
            side, ts = "Running now" + (f" in the {e['where']}" if e.get("where") else ""), e.get("runStart") or e.get("added")
        elif st == "inline":
            side, ts = f"In line in the {e['where']}" if e.get("where") else "In line", e.get("added")
        elif st == "done":
            side, ts = f"Done {clock(e.get('doneAt'), now)}" if e.get("doneAt") else "Done", \
                e.get("doneAt") or e.get("added")             # done at a time not known: sorted by when it was put in line
        elif st == "ended":
            side, ts = cap(why_words(e, now, boot)), (e.get("why") or {}).get("to") or e.get("added")
        else:
            side, ts = "Ended", e.get("added")
        out.append({"key": e["key"], "unit": e.get("unit") or "Sprites", "what": e.get("what") or "", "state": st, "group": group,
                    "side": side, "why": None,
                    "added": clock(e.get("added"), now), "queues": (e.get("queues") or [])[-3:], "labels": (e.get("labels") or [])[-2:],
                    "done": e.get("count"), "total": e.get("total"), "ts": ts or 0})
    out.sort(key=lambda v: -v["ts"])
    return {"counts": counts, "total": len(out), "items": out}


# ------------------------------------------------------------------------------------------------------------------- the snapshot
def page_version():
    """When index.html last changed: an open page that sees a new one reloads itself, so nobody looks at an old page."""
    try:
        return os.stat(os.path.join(HERE, "index.html")).st_mtime_ns
    except OSError:
        return None


def snapshot():
    now = time.time()
    try:
        procs = list_processes()
        source = "direct"
    except Exception:
        procs = list_processes_ps()
        source = "cim"
    by = {p["pid"]: p for p in procs}
    for p in procs:
        classify(p)

    def parent(p):
        q = by.get(p["ppid"])
        if not q or q is p:
            return None
        if p["start"] and q["start"] and q["start"] > p["start"] + 1:
            return None                                       # a newer process that reused the parent's id
        return q

    def ancestors(p):
        seen, q = set(), parent(p)
        while q and q["pid"] not in seen and len(seen) < 25:
            seen.add(q["pid"])
            yield q
            q = parent(q)

    jobs = [p for p in procs if p.get("job")]
    qprocs = [p for p in procs if p.get("queue")]
    for j in jobs:
        anc = list(ancestors(j))
        j["jobparent"] = next((a for a in anc if a.get("job")), None)
        j["queueproc"] = next((a for a in anc if a.get("queue")), None)
        j["redirect"] = next((a["redirect"] for a in anc if a.get("redirect")), None)
    # busy or only waiting its turn: the processor a job and the jobs under it used since the last reading
    act = busy_now(procs, now)
    for j in jobs:
        j["busy"] = act.get(j["pid"])
    for j in jobs:
        for a in ancestors(j):
            if a.get("job") and j["busy"] is not None:
                a["treebusy"] = (a.get("treebusy") or 0.0) + j["busy"]
    for j in jobs:
        j["idle"] = j["busy"] is not None and j["busy"] + (j.get("treebusy") or 0.0) < 0.01
    mattes = [j for j in jobs if j["job"]["kind"] == "matte"]
    unreadable =[p for p in procs if p.get("unreadable") and p["name"].lower() in ("python.exe", "cooker.exe")]

    # the queues running now, and their plans
    plans = {}
    for q in qprocs:
        if q["queue"] not in plans:
            plans[q["queue"]] = parse_queue(q["queue"])

    def counted(plan):
        for it in plan["items"]:
            if it["kind"] == "matte":
                it["total"] = it["last"] - it["first"] + 1
                it["count"] = frames_in(it["out"], it["first"], it["last"])[0]
        return plan

    # job cards: one per top job (a job with no job above it); a job below (the cut a finishing step runs) is its "now"
    cards, speed_now = [], None
    tops = [j for j in jobs if not j["jobparent"]]
    def expand(k, n=0):
        """a step that runs a step (the cut lane's corte-unidade.py -> salazar-v2-after-matte.py cut -> video_sprite.py): the cut or matte
        under it, not "Cutting the sprites" (the user, 2026-11-30 4:15 PM: "its doesnt tell me anything of whats going on in that cut")"""
        sub = [x for x in jobs if x["jobparent"] is k]
        if k["job"]["kind"] == "step" and sub and n < 4:
            return [d for x in sub for d in expand(x, n + 1)]
        return [k]

    for j in sorted(tops, key=lambda x: x["start"] or 0):
        kids = [d for k in jobs if k["jobparent"] is j for d in expand(k)]
        logs = [j.get("redirect")]
        qp = j["queueproc"]
        if qp and plans.get(qp["queue"]):
            ql = plans[qp["queue"]]["log"]
            logs.append(ql)
            if ql and os.path.isdir(os.path.dirname(ql)):
                logs += [os.path.join(os.path.dirname(ql), f) for f in os.listdir(os.path.dirname(ql))
                         if f.lower().endswith(".log") and now - os.path.getmtime(os.path.join(os.path.dirname(ql), f)) < 900][:12]
        k = j["job"]["kind"]
        if k == "matte":
            card = matte_job(j, mattes, logs, now)
            if card.get("speed") and card.get("state") != "waiting" and speed_now is None:
                speed_now = card["speed"]
        elif k == "cut":
            card = cut_with_copy(j, jobs, now)
        else:
            card = simple_job(j, now)
            if k == "step" and not j["job"].get("outside"):
                card["action"] = "Finishing for the game" if "after-matte" in j["job"]["script"].lower() else "Step"
                kid_specs = [kd["job"]["spec"] for kd in kids if kd["job"]["kind"] == "cut"]
                so_far = step_cuts_words(kid_specs, j["start"], now)
                # the unit's own set too, named by the step's word (corte-unidade.py garam-werewolf -> content/sprites/garam-werewolf),
                # when the cut running now is another set's (the werewolf's build ends cutting Garam's human "transform" clip: the card
                # showed those times as the werewolf's; the user, 2026-12-02: "seriously this one is busted")
                own = []
                for a in j["job"].get("args") or []:
                    d = os.path.join(ROOT, "content", "sprites", a)
                    if os.path.isdir(d) and not any(NC(os.path.dirname(s)) == NC(d) for s in kid_specs):
                        w = step_cuts_words([norm(os.path.join(d, "-"))], j["start"], now)
                        if w:
                            own.append(f"{unit_of_folder(a)}: " + w.replace("Done so far: ", "done ") + "")
                if own:
                    cur_unit = unit_of_spec(kid_specs[0]) if kid_specs else ""
                    so_far = "; ".join(own) + (f". Now {cur_unit}: " + so_far.replace("Done so far: ", "done ") if so_far and cur_unit else
                                               (". " + so_far if so_far else ""))
                if so_far:
                    card["soFar"] = so_far
                tries = lane_tries(plans.get(qp["queue"]) if qp else None, j["job"], now)
                if tries:
                    card["facts"].append(tries)
            for kid in kids:
                kk = kid["job"]["kind"]
                if kk == "cut":
                    sub = cut_with_copy(kid, jobs, now)      # Vespera's step -> its Alta cut -> that cut's Cinematic copy
                    card.update({x: sub[x] for x in ("done", "total", "label", "pct") if x in sub})
                    card["facts"] += sub["facts"]
                    card["now"] = sub["what"] + (" — " + sub["now"] if sub.get("now") else "")
                    if sub.get("unit") and sub["unit"] != card.get("unit"):       # another set than the card's unit: say whose
                        card["now"] = f"{sub['unit']}: " + card["now"][0].lower() + card["now"][1:]
                    if sub.get("short"):
                        card["short"] = sub["short"]
                    if sub.get("finish"):
                        card["finish"] = sub["finish"]
                elif kk == "matte":
                    sub = matte_job(kid, mattes, logs, now)
                    card.update({x: sub[x] for x in ("done", "total", "label", "pct") if x in sub})
                    card["facts"] += sub["facts"]
                    # a finishing step that finds a video not cut out yet mattes it first, then cuts (the Skeleton Warrior, 9:02 PM)
                    card["now"] = f"Cutting the figure out of its {sub['what'].lower()} video first (matte), then it cuts"
                    card["short"] = f"matte of its {sub['what'].lower()} first, {sub.get('pct', 0)}%, then the cut"
                    if sub.get("finish"):
                        card["finish"] = sub["finish"]
                    if sub.get("speed") and speed_now is None:
                        speed_now = sub["speed"]
                else:
                    card["now"] = cap(describe_item(kid["job"], now_words=True)[1])
        if j["idle"]:                 # it sleeps until the jobs ahead of it end: in line, not working
            card["state"], card["action"] = "waiting", "Waiting its turn"
            # what it waits for, when its own log says (Vespera V3 waited 4 h for free memory, 2026-12-01, and the card said only "the
            # jobs ahead of it"; the user: "ela me parece travada")
            lg = card.get("log")
            if lg and re.search(r"(?i)\bwaiting\b|esperando", lg.get("text") or ""):
                card["now"] = f"Not using the PC right now. Its log ({lg['at']}): {lg['text']}"
            else:
                card["now"] = "Not using the PC right now: it starts its work when the jobs ahead of it end"
            card.pop("finish", None)
            card.pop("short", None)
            card["facts"] = [f for f in card.get("facts", []) if f[0] not in ("Done at about", "Pace", "Speed")]
        card["id"] = f"job-{j['pid']}"
        card["running"] = span(now - j["start"]) if j["start"] else None
        if card.get("started"):
            if j["idle"]:
                card["facts"].append(["In line since", card["started"], "waiting " + card["running"] if card["running"] else ""])
            else:
                card["facts"].append(["Started", card["started"], "running " + card["running"] if card["running"] else ""])
        if not j["idle"] and j["busy"] is not None:     # what it is doing to the PC right now, so even a job with no steps shows it is alive
            use = j["busy"] + (j.get("treebusy") or 0.0)
            card["facts"].append(["Using the PC now", f"{use:.1f} processor threads" if use >= 0.1 else "almost nothing",
                                  "measured over the last seconds"])
        card["queue"] = queue_name(plans[qp["queue"]]) if qp and plans.get(qp["queue"]) else None
        card["queueId"] = f"q-{qp['pid']}" if qp else None
        card["pid"] = j["pid"]
        cards.append(card)

    # the queues: running (working, waiting its turn, or a window left open after its list ended), then the ones not running
    boot = None
    try:
        k32 = ctypes.windll.kernel32
        k32.GetTickCount64.restype = ctypes.c_ulonglong
        boot = now - k32.GetTickCount64() / 1000.0
    except Exception:
        pass
    queues, live_plans = [], []
    log_users = {}      # a log several running lanes write (vespera-v3-mattes2..5.ps1 and vespera-v3-depois-salazar.py): its last word is not each one's
    for q in qprocs:
        if plans.get(q["queue"]):
            lg = q.get("qlog") or plans[q["queue"]]["log"]
            log_users[lg] = log_users.get(lg, 0) + 1
    for q in qprocs:
        plan = plans.get(q["queue"])
        if not plan:
            continue
        counted(plan)
        mine = [j for j in jobs if j["queueproc"] is q]
        working = any(not j["jobparent"] and not j["idle"] for j in mine)
        if working:
            _quiet.pop(q["pid"], None)
        else:
            _quiet.setdefault(q["pid"], now)
        noexit = "-noexit" in (q["cmd"] or "").lower()
        idle = not working and noexit and now - _quiet[q["pid"]] >= 20     # seen empty twice: not a gap between two commands
        fm = re.search(r"(?i)-From\s+(\d+)", q["cmd"] or "")
        start_at = 0
        if fm and plan["groups"]:
            f = int(fm.group(1)) - 1
            start_at = next((i for i, it in enumerate(plan["items"]) if it["group"] >= f), len(plan["items"]))
        qlog = q.get("qlog") or plan["log"]
        text, mt = tail(qlog, 32768) if qlog else ("", None)
        sts, cur = row_status(plan["items"], "idle" if idle else "running", mine, start_at, () if mine else exit_names(text))
        sl = steps_log(qlog)
        if sl:
            sts = apply_steps(plan["items"], sts, sl, not idle)
        sts = lane_states(plan["items"], sts)
        rows = build_rows(plan, sts)
        left = sum(it["total"] - it["count"] for it, st in zip(plan["items"], sts) if it["kind"] == "matte" and st != "done")
        if working:
            state, stext = "working", "Working"
        elif idle:
            state, stext = "idle", ("Its window is open, but nothing is running in it: its list reached its end (it finished, or an "
                                    "error ended it). Its own window says which.")
        elif noexit:
            state, stext = "waiting", "Between two steps"
        else:
            state, stext = "waiting", "Waiting for its turn" + (": another job is using the PC" if jobs else "")
        started = f"Started {clock(q['start'], now)}" if q["start"] else ""
        if fm:
            started += f", from step {fm.group(1)} (the steps before it were already done)"
        entry = {"id": f"q-{q['pid']}", "name": queue_name(plan), "file": os.path.relpath(plan["path"], ROOT), "state": state,
                 "stateText": stext, "started": started, "rows": rows, "framesLeft": left,
                 "summary": None if plan["groups"] else group_title(plan["items"])[1]}
        if left and speed_now:
            entry["mattesLeft"] = f"{left:,} matte frames still to do in this queue: about {span(left * speed_now)} at " \
                                  f"{speed_now:.1f} s a frame (the speed measured now)"
        elif left:
            entry["mattesLeft"] = f"{left:,} matte frames still to do in this queue (no matte runs now, so no speed is measured)"
        nxt = [r for r in rows if r["status"] == "waiting"][:3]
        entry["next"] = [r["title"] + (": " + r["sub"] if r.get("sub") else "") for r in nxt]
        if mt:
            last = last_line(text)
            entry["lastWord"] = log_words(last, now, text)
            if line_time(last):     # a log still held open by its queue keeps an old file time: only a time the line itself says
                entry["lastWordAt"] = clock(line_time(last), now)
            # a lane whose last word says what it waits for (vespera-v3-depois-salazar.py: "waiting for the whole Salazar V2 set ..."):
            # that, not a generic "waiting for its turn"
            said = re.sub(r"\s*\d{4}-\d\d-\d\dT\d\d:\d\d:\d\d\s*$", "", last.strip())
            said = re.sub(r"^\d{1,2}:\d\d(:\d\d)?\s*[AP]M\s+", "", said)
            if not working and said.lower().startswith("waiting for") and log_users.get(qlog, 0) <= 1:
                entry["stateText"] = said[:1].upper() + said[1:]
        # a lane that first waits for another one's end (vespera-v3-mattes3.ps1: "... CommandLine -match 'vespera-v3-mattes2\.ps1' ...
        # Wait-Process"): which one
        if not working and not mine:
            try:
                with open(plan["path"], encoding="utf-8-sig", errors="replace") as f:
                    src = f.read(65536)
            except OSError:
                src = ""
            for wm in re.finditer(r"CommandLine\s+-match[\s\"]*'([^']+)'", src):
                other = wm.group(1).replace("\\", "")
                if "video_matte" in other or not re.search(r"\.(py|ps1)$", other) and not re.search(r"^[\w\-]+$", other):
                    continue
                if re.search(r"Wait-Process|WaitForSingleObject", src[wm.end():wm.end() + 900]):
                    entry["stateText"] = f"Waiting for {other} to end: it starts the moment that one ends"
                    break
        if sl and sl["failed"] and not working:
            entry["state"], entry["stateText"] = "failed", f"An error ended it in step {sl['failed']}. Its log says which command failed."
        # a lane that says what it waits for (<lane>.note.txt, fila-cortes-mc2.py): that, not a generic "waiting for its turn"
        nf = os.path.splitext(plan["path"])[0] + ".note.txt"
        if os.path.exists(nf):
            ntext, _ = tail(nf, 2048)
            if ntext.strip():
                entry["note"] = ntext.strip()
                if not working:
                    entry["stateText"] = entry["note"]
        # a lane whose own status file says a job of it runs now (one it adopted after a restart is not its child process): working
        if entry["state"] == "waiting" and any(r.get("status") == "now" for r in rows):
            entry["state"] = "working"
        queues.append(entry)
        live_plans.append((plan, sts, entry, idle, mine))
    for card in cards:
        qe = next((e for e in queues if e["id"] == card.get("queueId")), None)
        if qe:
            card["next"] = qe["next"]
    # a waiting job: what is working ahead of it right now, each with its measured finish time, so its card moves while it waits
    ahead = []
    for c in cards:
        if c.get("state") != "waiting":
            if c["kind"] == "matte":
                words = f"{c['what'][:1].lower() + c['what'][1:]} matte, {c.get('pct', 0)}%"
            else:
                words = c.get("short") or (c.get("now") or c["what"])
                words = words[:1].lower() + words[1:]
            ahead.append(f"{c['unit']}: {words}" + (f", done about {clock(c['finish'], now)}" if c.get("finish") and
                                                    "done about" not in words else ""))
    for c in cards:
        if c.get("state") == "waiting":
            c["ahead"] = ahead

    # the saved list: what the open queues say of each piece of their work, the jobs running now, and every queue script on disk
    # (any age): nothing seen once is ever dropped
    obs = {}
    for plan, sts, entry, idle, mine in live_plans:
        try:
            smt = os.path.getmtime(plan["path"])
        except OSError:
            smt = None
        ended = idle or entry["state"] == "failed"
        n = 0
        for it, st in zip(plan["items"], sts):
            start = None
            if st == "now":
                jn = next((j for j in mine if same(it, j["job"])), None)
                state, why = ("inline" if jn and jn["idle"] else "running"), None
                start = (jn and jn["start"]) or now
            elif st == "done":
                state, why = "done", None
            elif st == "waiting" and not ended:
                state, why = "inline", None
            elif st == "failed":
                state, why = "todo", {"code": "error", "queue": entry["name"]}
            elif st == "stopped":
                state, why = "todo", {"code": "unfinished"}
            else:
                state, why = "todo", {"code": "listEnded", "queue": entry["name"]}
            observe(obs, it, state, plan, n, why, added=smt, start=start)
            if it["kind"] == "cook":
                n += 1
    for j in jobs:                    # a job no open queue's list shows as its current step: seen running on its own account
        qp = j["queueproc"]
        lp = next((x for x in live_plans if qp and x[0]["path"] == qp["queue"]), None)
        if lp and any(st == "now" and same(it, j["job"]) for it, st in zip(lp[0]["items"], lp[1])):
            continue
        jb = dict(j["job"])
        if jb["kind"] == "matte":
            jb["total"] = jb["last"] - jb["first"] + 1
            jb["count"] = frames_in(jb["out"], jb["first"], jb["last"])[0]
        observe(obs, jb, "inline" if j["idle"] else "running", None, 0, None, added=j["start"] or now, start=j["start"] or now)
        if lp:
            obs[work_key(jb, None, 0, j["start"] or now)][-1]["queue"] = lp[2]["name"]
    running_paths = {q["queue"] for q in qprocs}
    _lane_scripts_now.clear()
    _lane_scripts_now.update(os.path.basename(p).lower() for p in running_paths if p)
    running_logs = {plans[p]["log"] for p in plans if plans[p] and plans[p]["log"]} | {q["qlog"] for q in qprocs if q.get("qlog")}
    try:
        names = [os.path.join(VC, f) for f in os.listdir(VC) if f.lower().endswith((".ps1", ".py")) and not f.lower().startswith(QUEUE_SKIP)]
    except OSError:
        names = []
    names = [f for f in names if f.lower().endswith(".ps1") or py_queue_text(norm(f)) is not None]
    names.append(os.path.join(ROOT, "run_all.ps1"))
    cands = []
    for f in names:
        path = norm(f)
        if path in running_paths:
            continue
        plan = parse_queue(path)
        if not plan or not plan["items"]:
            continue
        try:
            smt = os.path.getmtime(path)
        except OSError:
            continue
        cands.append((plan, smt))
    seen_logs = set()
    for plan, smt in sorted(cands, key=lambda x: -x[1]):
        counted(plan)
        log, lmt = plan["log"], None
        if log:
            try:
                lmt = os.path.getmtime(log)
            except OSError:
                lmt = None
        if lmt is None:               # no log: only the frames on disk tell anything
            sts = ["done" if it["kind"] == "matte" and it["count"] >= it["total"] else "nolog" for it in plan["items"]]
            lt = None
        else:
            shared = log in seen_logs or log in running_logs       # a log another (newer or running) script writes: its end is not ours
            seen_logs.add(log)
            text, _ = tail(log, 32768)
            last = last_line(text)
            lt = line_time(last) or lmt
            sl = None if shared else steps_log(log)
            done_all = not shared and ("all done" in last.lower() or bool(sl and sl["all"]))
            sts, _ = row_status(plan["items"], "finished" if done_all else "stopped", (), 0, exit_names(text))
            if sl and not done_all:
                sts = apply_steps(plan["items"], sts, sl, False)
            sts = lane_states(plan["items"], sts)
        n = 0
        for it, st in zip(plan["items"], sts):
            if st == "done":
                observe(obs, it, "done", plan, n, None, added=smt, t=lt or smt)
            else:
                why = {"code": "noLog"} if st == "nolog" else {"code": "error", "queue": queue_name(plan)} if st == "failed" \
                    else {"code": "queueEnded", "at": lt}
                observe(obs, it, "todo", plan, n, why, added=smt)
            if it["kind"] == "cook":
                n += 1
    book_update(obs, now, boot)
    book_save(now)
    saved = saved_view(now, boot)
    # a lane that stopped at an error says so at the top of the page, never in silence (the user, 2026-11-29 11:28 PM: "cutting not running
    # again": the cut lane had stopped at 11:05 PM on a failed write and nothing on the page said it)
    problems = []
    try:
        lane_states_files = [f for f in os.listdir(VC) if f.endswith(".status.json")]
    except OSError:
        lane_states_files = []
    for f in lane_states_files:
        lane = norm(os.path.join(VC, f[:-len(".status.json")] + ".py"))
        if lane in running_paths:
            continue
        rows = load_json(os.path.join(VC, f)) or []
        bad = [r for r in rows if isinstance(r, dict) and r.get("state") == "failed"]
        if bad:
            b = bad[0]
            when = clock(os.path.getmtime(os.path.join(VC, f)), now)
            problems.append(f"The cut lane stopped at an error at {when}: “{b.get('name')}” ({b.get('script')} {' '.join(map(str, b.get('args') or []))}) "
                            f"failed. Nothing after it runs until that step is fixed and the lane is started again.")
    # a lane that carries the word video_matte.py in its own command line without a matte of its own running holds every matte started
    # after it (video_matte.py waits for every older process with the word): kael-v3e/final-walk-fila.py --turn=...video_matte.py, 2026-12-03
    # 2:05 AM, waited for iso-34-fila.py while iso-34-fila.py's next matte waited for it (the user: "não tem nada rodando agora")
    word = [p for p in procs if p["name"].lower() == "python.exe" and p.get("start") and "video_matte.py" in (p.get("cmd") or "").lower()]
    real_m = [p for p in word if re.search(r"sprites[\\/]+video_matte\.py", p.get("cmd") or "", re.I)]
    for p in word:
        if p in real_m or any(m["ppid"] == p["pid"] for m in real_m):
            continue
        held = [m for m in real_m if (m["start"], m["pid"]) > (p["start"], p["pid"]) and m["ppid"] != p["pid"]
                and act.get(m["pid"], 0) < 0.05]
        if held:
            s = re.search(r"([\w\-]+\.py)", (p.get("cmd") or "").split(".exe", 1)[-1])
            problems.append(f"No matte can start: {s.group(1) if s else p['pid']} (started {clock(p['start'], now)}) carries the word "
                            f"video_matte.py in its command line and runs no matte, so the {len(held)} matte{'s' if len(held) != 1 else ''} "
                            f"started after it wait for it. It has to be started again without that word.")
    lock = matte_lock(procs)
    if lock:
        def who(p):
            if p.get("job") and p["job"].get("kind") == "matte":
                unit, anim = matte_names(p["job"]["out"])
                return f"{unit} {anim or ''} matte (started {clock(p['start'], now)})".replace("  ", " ")
            s = re.search(r"([\w\-]+\.py)", (p.get("cmd") or "").split(".exe", 1)[-1])
            return f"the lane {s.group(1) if s else p['pid']} (started {clock(p['start'], now)})"
        names = [who(p) for p in lock]
        chain = "; ".join(f"{a} waits for {b}" for a, b in zip(names, names[1:] + names[:1]))
        problems.append(f"No matte can start: they wait for each other ({chain}). It never ends by itself: one of them has to be ended "
                        f"and started again after the others.")
    held = cut_turn_block(procs, act)
    if held:
        def step_name(p):
            s = re.search(r"([\w\-]+-after-matte\.py)((?:\s+[\w\-]+)*)", p.get("cmd") or "", re.I)
            return f"{s.group(1)}{s.group(2)}" if s else str(p["pid"])
        since, ys = held

        def says(p):
            lg = step_log(step_name(p).split()[0], now)
            return f"its log: “{lg['text']}”" if lg else "its log says nothing"
        problems.append(f"No cut has run since {clock(since, now)}, yet {len(ys)} cut step{'s' if len(ys) != 1 else ''} "
                        f"{'wait' if len(ys) != 1 else 'waits'}: " + "; ".join(f"{step_name(y)} (started {clock(y['start'], now)}), {says(y)}"
                                                                          for y in ys) + ".")

    # the headline
    bits = []
    for c in [c for c in cards if c.get("state") != "waiting"]:    # only what works: the waiting ones are listed apart on the page
        if c["kind"] == "matte":
            b = f"{c['unit']}: {c['what'].lower()} matte, {c.get('pct', 0)}%"
            if c.get("finish"):
                b += f", done about {clock(c['finish'], now)}"
        elif c.get("short"):
            b = f"{c['unit']}: {c['short']}"
            if c.get("finish"):
                b += f", done about {clock(c['finish'], now)}"
        elif c.get("now"):
            b = f"{c['unit']}: {c['now'][:1].lower() + c['now'][1:]}"
            if c.get("total"):
                b += f" ({c.get('done', 0)} of {c['total']} {c.get('label', '')})"
            if c.get("finish"):
                b += f", done about {clock(c['finish'], now)}"
        else:
            b = f"{c['unit']}: {c['what'].lower()}"
        bits.append(b)
    notes = None
    try:
        st = os.stat(NOTES)
        with open(NOTES, encoding="utf-8", errors="replace") as f:
            notes = {"updated": clock(st.st_mtime, now), "text": f.read(120000)}
    except OSError:
        pass
    return {
        "now": clock(now, now), "nowFull": datetime.fromtimestamp(now).strftime("%I:%M:%S %p").lstrip("0"), "ts": now,
        "headline": bits, "jobs": cards, "queues": queues, "saved": saved, "notes": notes, "page": page_version(), "problems": problems,
        "laneNotes": [f"{q['name']}: {q['note']}" for q in queues if q.get("note") and q["state"] != "working"],
        "unreadable": len(unreadable), "source": source, "boot": clock(boot, now) if boot else None,
        "counts": {"working": sum(1 for c in cards if c.get("state") != "waiting"),
                   "waitingJobs": sum(1 for c in cards if c.get("state") == "waiting"), "queues": len(queues), "waiting": sum(1 for q in queues if q["state"] == "waiting"),
                   "idle": sum(1 for q in queues if q["state"] == "idle"),
                   "inline": saved["counts"]["inline"], "saved": saved["total"]},
    }


# ------------------------------------------------------------------------------------------------------------------- the server
_lock = threading.Lock()
_last = {"t": 0.0, "body": b""}


def status_body():
    with _lock:
        if time.time() - _last["t"] >= SNAPSHOT_EVERY or not _last["body"]:
            try:
                data = snapshot()
            except Exception as e:                            # the page shows it; the server keeps running
                traceback.print_exc()
                data = {"error": f"{type(e).__name__}: {e}", "now": clock(time.time(), time.time())}
            _last["body"] = json.dumps(data, ensure_ascii=False).encode("utf-8")
            _last["t"] = time.time()
        return _last["body"]


class Handler(BaseHTTPRequestHandler):
    def _send(self, code, body, ctype):
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        if self.command != "HEAD":
            self.wfile.write(body)

    def do_GET(self):
        path = self.path.split("?", 1)[0]
        if path in ("/", "/index.html"):
            try:
                with open(os.path.join(HERE, "index.html"), "rb") as f:
                    body = f.read()
            except OSError:
                body = b"index.html is missing"
            self._send(200, body, "text/html; charset=utf-8")
        elif path == "/api/status":
            self._send(200, status_body(), "application/json; charset=utf-8")
        else:
            self._send(404, b"not found", "text/plain; charset=utf-8")

    do_HEAD = do_GET

    def log_message(self, *a):
        pass


class Server(ThreadingHTTPServer):
    """One reader per port: on Windows a reused address would let a second copy share the port, so the port is held exclusively."""
    allow_reuse_address = False
    daemon_threads = True

    def server_bind(self):
        if hasattr(socket, "SO_EXCLUSIVEADDRUSE"):
            self.socket.setsockopt(socket.SOL_SOCKET, socket.SO_EXCLUSIVEADDRUSE, 1)
        super().server_bind()


def recorder():
    """Keeps the saved list up to date while the reader runs, whether or not a page is open."""
    while True:
        try:
            status_body()
        except Exception:
            traceback.print_exc()
        time.sleep(RECORD_EVERY)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", type=int, default=8737)
    ap.add_argument("--once", action="store_true")
    ap.add_argument("--open", action="store_true", help="open the page in the default browser")
    ap.add_argument("--saved-list", help="the saved list's file (build/status-app/saved-list.json unless another is named)")
    a = ap.parse_args()
    if a.saved_list:
        _book["path"] = os.path.abspath(a.saved_list)
    if a.once:
        sys.stdout.reconfigure(encoding="utf-8")
        print(json.dumps(snapshot(), ensure_ascii=False, indent=1))
        return
    url = f"http://127.0.0.1:{a.port}/"
    try:
        srv = Server(("127.0.0.1", a.port), Handler)
    except OSError:
        if a.open:                 # the reader already runs (STATUS.bat clicked again, or the app's own preview): only show the page
            webbrowser.open(url)
            return
        raise
    print(f"status page on {url} (it starts, stops or changes no job; it saves only its own list, {_book['path']})", flush=True)
    # one processor reading before the first page: without it the first page after a start showed every waiting job as working
    try:
        busy_now(list_processes(), time.time())
        time.sleep(5.5)
    except Exception:
        traceback.print_exc()
    threading.Thread(target=recorder, daemon=True).start()
    if a.open:
        threading.Timer(0.3, webbrowser.open, args=(url,)).start()
    srv.serve_forever()


if __name__ == "__main__":
    main()
