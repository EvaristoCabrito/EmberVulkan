"""EmberEngineB background work: a read-only status page of every sprite job running on this PC.

    python -I tools/status-app/server.py [--port 8737] [--once] [--open]

STATUS.bat (in the EmberEngineB folder) starts it with pythonw (no window) and --open: the page opens in the default browser; when the reader is
already running, --open only opens the page.

http://127.0.0.1:8737/ is the page (index.html next to this file), /api/status the data it shows. The user, 2026-11-26: "cant you just
make a proper app that shows what youre doing and doesnt look like a DOS trash?"; it replaces the console progress tables.

It only READS: the Windows process list (command lines and start times), the alpha-NNNN.png files in the matte folders, the clip folders
of a cut, the tails of the queue logs, the queue scripts (build/video-cut/*.ps1, run_all.ps1) and build/RODANDO.md. It never starts,
stops, reorders or relaunches a job, opens no window and answers only this PC (127.0.0.1). One snapshot at most every 10 s, whatever the
number of open pages; queue scripts, specs, folder counts and log tails are cached until their files change. Speeds and finish times are
only measured ones: the time between the newest alpha files of a running matte (or the "s a frame" its log writes), the time per part of a
running cut. --once prints one snapshot as JSON and exits.
"""
import argparse
import ctypes
import json
import os
import re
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
STOPPED_HOURS = 48         # a queue that is not running is listed as stopped while its log is younger than this
FINISHED_HOURS = 12        # and as finished (its log ends with "all done") while younger than this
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
}
SCRIPT_UNITS = {
    "garam": "Garam", "garran": "Garam", "neera": "Neera", "neera2": "Neera", "neera3": "Neera", "vespera": "Vespera",
    "mushroom-r": "Ember Mushroom", "troll-r": "Cave Troll", "horse-r": "Horse", "horses": "Horses", "vanguard-r": "Embered Vanguard",
    "sahagin-r": "Sahagin", "radiant-r": "Radiant Familiar", "planta-sapling": "Carnivorous Plant and Sapling",
    "birolhos-r": "Birolhos", "birolho1": "Birolho", "birolho": "Birolho", "skeleton-r": "Skeleton Warrior", "bat": "Bat",
    "isolde": "Isolde", "kael": "Kael", "aldric": "Aldric", "beetle": "Beetle", "beetle-1080": "Deepground Beetle",
    "animals": "Animals", "hypostasis": "Hypostasis", "telesm": "Telesm", "voss": "Voss", "witch": "Witch",
}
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
    return FOLDER_UNITS.get(base) or titled(base)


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
    if len(parts) == 1:
        return unit_of_folder(parts[0]), ""
    if len(parts) == 2 and parts[0].lower() in ANIMS:      # updown\sickrat: the move first, the unit second
        return unit_of_folder(parts[1]), anim_of(parts[0])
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
    return titled(s.split("-")[0]) if s else "Sprites"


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
    c, e, k, u = (ctypes.c_ulonglong() for _ in range(4))
    if not k32.GetProcessTimes(h, ctypes.byref(c), ctypes.byref(e), ctypes.byref(k), ctypes.byref(u)):
        return None
    return (c.value - 116444736000000000) / 1e7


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
            p["start"] = _started(k32, h)
        finally:
            k32.CloseHandle(h)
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


def parse_queue(path):
    """{'items': [...], 'groups': [(position, title)], 'log': path or None} of a queue script, cached until the file changes."""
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
        if m and under_root(norm(m.group(1))):
            args = []
            for a in m.group(2).split():
                if a.startswith("-") or ">" in a or not re.fullmatch(r"[\w][\w\-]*", a):
                    break
                args.append(a)
            p["job"] = {"kind": "step", "script": os.path.basename(norm(m.group(1))), "args": args}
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


def cut_job(p, now):
    j = p["job"]
    spec = load_json(j["spec"]) or {}
    only = set(filter(None, j["only"].split(",")))
    clips = [c for c in spec.get("clips", []) if isinstance(c, dict) and (not only or c.get("clip") in only)]
    here = os.path.dirname(j["spec"])
    start = p["start"] or 0
    parts, done_t = [], []
    for c in clips:
        od = os.path.join(here, f"{c.get('clip')}-{c.get('version', spec.get('version', ''))}")
        t = newest_png(od)
        ok = t is not None and t >= start - 1
        parts.append((c.get("clip"), ok))
        if ok:
            done_t.append(t)
    done = sum(1 for _, ok in parts if ok)
    total = len(parts)
    cur = next((name for name, ok in parts if not ok), None)
    v = version_of(j["spec"])
    card = {"kind": "cut", "unit": unit_of_spec(j["spec"]), "what": f"Cutting the {v} version",
            "action": "Cut: making the game's sprites", "done": done, "total": total, "label": "parts", "facts": [],
            "started": clock(p["start"], now), "warn": None}
    if cur:
        part = CLIPS.get(cur, titled(cur).lower())
        card["now"] = f"Part {done + 1} of {total}: {part}"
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


def simple_job(p, now):
    unit, what = describe_item(p["job"], now_words=True)
    return {"kind": p["job"]["kind"], "unit": unit or "Sprites", "what": cap(what),
            "action": "Cook: packing the game" if p["job"]["kind"] == "cook" else "Step", "facts": [],
            "started": clock(p["start"], now), "warn": None}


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
                continue
            m = re.match(r"\s*FALHOU: passo (\d+)\.", line)
            if m:
                s["failed"] = int(m.group(1))
                continue
            m = re.match(r"\s*Recome\S* no passo (\d+)", line)
            if m:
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
    return (" and ".join(units[:2]) + (" and more" if len(units) > 2 else "")) + " queue"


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


# ------------------------------------------------------------------------------------------------------------------- the snapshot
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
    mattes = [j for j in jobs if j["job"]["kind"] == "matte"]
    unreadable = [p for p in procs if p.get("unreadable") and p["name"].lower() in ("python.exe", "cooker.exe")]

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
    for j in sorted(tops, key=lambda x: x["start"] or 0):
        kids = [k for k in jobs if k["jobparent"] is j]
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
            card = cut_job(j, now)
        else:
            card = simple_job(j, now)
            if k == "step":
                card["action"] = "Finishing for the game" if "after-matte" in j["job"]["script"].lower() else "Step"
            for kid in kids:
                kk = kid["job"]["kind"]
                if kk == "cut":
                    sub = cut_job(kid, now)
                    card.update({x: sub[x] for x in ("done", "total", "label", "pct") if x in sub})
                    card["facts"] += sub["facts"]
                    card["now"] = sub["what"] + (" — " + sub["now"] if sub.get("now") else "")
                    if sub.get("short"):
                        card["short"] = sub["short"]
                    if sub.get("finish"):
                        card["finish"] = sub["finish"]
                elif kk == "matte":
                    sub = matte_job(kid, mattes, logs, now)
                    card.update({x: sub[x] for x in ("done", "total", "label", "pct") if x in sub})
                    card["facts"] += sub["facts"]
                    card["now"] = f"Matte: {sub['what'].lower()}"
                    if sub.get("speed") and speed_now is None:
                        speed_now = sub["speed"]
                else:
                    card["now"] = cap(describe_item(kid["job"], now_words=True)[1])
        card["id"] = f"job-{j['pid']}"
        card["running"] = span(now - j["start"]) if j["start"] else None
        if card.get("started"):
            card["facts"].append(["Started", card["started"], "running " + card["running"] if card["running"] else ""])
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
    queues, live_items = [], []
    for q in qprocs:
        plan = plans.get(q["queue"])
        if not plan:
            continue
        counted(plan)
        mine = [j for j in jobs if j["queueproc"] is q]
        working = any(not j["jobparent"] for j in mine)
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
        rows = build_rows(plan, sts)
        left = sum(it["total"] - it["count"] for it, st in zip(plan["items"], sts) if it["kind"] == "matte" and st != "done")
        if working:
            state, stext = "working", "Working"
        elif idle:
            state, stext = "idle", ("Its window is open, but nothing is running in it: its list reached its end (it finished, or it "
                                    "stopped at an error). Its own window says which.")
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
        if sl and sl["failed"]:
            entry["state"], entry["stateText"] = "failed", f"Stopped at an error in step {sl['failed']}. Its log says which command failed."
        queues.append(entry)
        live_items += [(entry, it, st) for it, st in zip(plan["items"], sts)]
    for card in cards:
        qe = next((e for e in queues if e["id"] == card.get("queueId")), None)
        if qe:
            card["next"] = qe["next"]

    running_paths = {q["queue"] for q in qprocs}
    running_logs = {plans[p]["log"] for p in plans if plans[p] and plans[p]["log"]} | {q["qlog"] for q in qprocs if q.get("qlog")}
    stopped, finished, seen_logs = [], [], set()
    try:
        names = [os.path.join(VC, f) for f in os.listdir(VC) if f.lower().endswith(".ps1") and not f.lower().startswith(QUEUE_SKIP)]
    except OSError:
        names = []
    names.append(os.path.join(ROOT, "run_all.ps1"))
    cands = []
    for f in names:
        path = norm(f)
        if path in running_paths:
            continue
        plan = parse_queue(path)
        if not plan or not plan["items"] or not plan["log"]:
            continue
        try:
            lmt = os.path.getmtime(plan["log"])
            smt = os.path.getmtime(path)
        except OSError:
            continue
        if now - lmt > STOPPED_HOURS * 3600:
            continue
        cands.append((plan, lmt, smt))
    for plan, lmt, smt in sorted(cands, key=lambda x: -x[2]):
        if plan["log"] in seen_logs or plan["log"] in running_logs:
            continue                                          # one log shared by an older script: the newest script speaks for it
        seen_logs.add(plan["log"])
        text, _ = tail(plan["log"], 32768)
        last = last_line(text)
        lt = line_time(last) or lmt
        counted(plan)
        sl = steps_log(plan["log"])
        done_all = "all done" in last.lower() or bool(sl and sl["all"])
        sts, _ = row_status(plan["items"], "finished" if done_all else "stopped", (), 0, exit_names(text))
        if sl and not done_all:
            sts = apply_steps(plan["items"], sts, sl, False)
        if done_all:
            if now - lt < FINISHED_HOURS * 3600:
                finished.append({"name": queue_name(plan), "file": os.path.relpath(plan["path"], ROOT), "at": clock(lt, now), "atTs": lt})
            continue
        open_items = [(it, st) for it, st in zip(plan["items"], sts) if st != "done"]
        if not open_items:
            continue
        rows, elsewhere = [], 0
        for it, st in open_items:
            v = item_view(it, st)
            hits = [(e, s) for e, li, s in live_items if same(li, it)]
            hit = next((h for h in hits if h[1] != "done"), None) or (hits[0] if hits else None)
            if hit:
                elsewhere += 1
                status = "doneElsewhere" if hit[1] == "done" else "moved"
            else:
                status = "stopped" if st == "stopped" else "left"
            rows.append({"title": v["unit"] or "Sprites", "sub": v["what"], "status": status, "done": v.get("done"),
                         "total": v.get("total"), "where": hit[0]["name"] if hit else None})
        entry = {"id": "s-" + re.sub(r"\W+", "-", os.path.basename(plan["path"]).lower()), "name": queue_name(plan),
                 "file": os.path.relpath(plan["path"], ROOT), "state": "stopped", "lastWord": log_words(last, now, text),
                 "lastWordAt": clock(lt, now), "lastTs": lt, "rows": rows, "doneCount": sts.count("done"), "count": len(sts),
                 "allMoved": elsewhere == len(rows), "recent": now - lt < 24 * 3600,
                 "summary": None if plan["groups"] else group_title(plan["items"])[1]}
        where = next((r["where"] for r in rows if r["where"]), None)
        if entry["allMoved"]:
            entry["stateText"] = f"Not running. Everything it had left is done or in line in the {where}."
        elif elsewhere:
            entry["stateText"] = f"Not running. Part of what it had left is in the {where}'s list; nothing else is doing the rest."
        else:
            entry["stateText"] = "Not running, and nothing else is doing what it had left."
        if sl and sl["failed"]:
            entry["stateText"] = f"Stopped at an error in step {sl['failed']}. " + entry["stateText"]
        if boot and lt < boot:
            entry["restart"] = f"Its last word came before the PC restarted at {clock(boot, now)}."
        stopped.append(entry)
    stopped.sort(key=lambda e: -e["lastTs"])
    finished.sort(key=lambda e: -e["atTs"])

    # the headline
    bits = []
    for c in cards:
        if c["kind"] == "matte" and c.get("state") != "waiting":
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
        "headline": bits, "jobs": cards, "queues": queues, "stopped": stopped, "finished": finished, "notes": notes,
        "unreadable": len(unreadable), "source": source, "boot": clock(boot, now) if boot else None,
        "counts": {"working": len(cards), "queues": len(queues), "waiting": sum(1 for q in queues if q["state"] == "waiting"),
                   "idle": sum(1 for q in queues if q["state"] == "idle"),
                   "stopped": sum(1 for s in stopped if s["recent"] and not s["allMoved"]),
                   "elsewhere": sum(1 for s in stopped if s["recent"] and s["allMoved"]),
                   "older": sum(1 for s in stopped if not s["recent"])},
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


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", type=int, default=8737)
    ap.add_argument("--once", action="store_true")
    ap.add_argument("--open", action="store_true", help="open the page in the default browser")
    a = ap.parse_args()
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
    print(f"status page on {url} (read-only)", flush=True)
    if a.open:
        threading.Timer(0.3, webbrowser.open, args=(url,)).start()
    srv.serve_forever()


if __name__ == "__main__":
    main()
