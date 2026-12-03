"""A matte lane's list, by a dry run of the lane itself (the status app's reader calls it every 2 minutes for a running lane: one with a
<lane>.plan.json beside it, such as build/video-cut/fila-mc.py, or any running script that calls video_matte.py in a shape the reader
cannot read line by line, such as novos-34-fila.py / mc-34-fila.py / birolho-legs-r03.py: a list of videos and a loop; the user,
2026-12-02: "none of the newly added jobs appear in the list, it must auto update"). The lane's own code decides what it would matte and in
what order (what it reads from other files included). Nothing is run and nothing is changed: every subprocess call is caught and only
video_matte.py calls are written down; every file the lane would write, rename, move or delete goes nowhere; waits return at once (and a
wait that never ends is cut short); another script it would load is not loaded. The mattes already whole are skipped by the lane's own
check when it has one, so the list is what is still in line; whatever stops the dry run, the mattes seen until then are written.

    python -I tools/status-app/lane_plan.py <lane.py> <out.json>
"""
import builtins
import importlib.util
import json
import os
import shutil
import sys
import time
import types

lane, out = sys.argv[1], sys.argv[2]
calls = []


class _Done:
    returncode = 0
    stdout = ""
    stderr = ""
    pid = 0

    def wait(self, *a, **k):
        return 0

    def poll(self):
        return 0

    def communicate(self, *a, **k):
        return "", ""


class _Stuck(Exception):
    pass


class _Blocked(Exception):
    pass


def _note(args):
    if isinstance(args, (list, tuple)):
        s = [str(x) for x in args]
        j = next((i for i, x in enumerate(s) if x.replace("\\", "/").endswith("video_matte.py")), None)
        if j is not None and len(s) > j + 4:
            try:
                calls.append({"video": s[j + 1], "out": s[j + 2], "first": int(s[j + 3]), "last": int(s[j + 4])})
            except ValueError:
                pass


def _run(args, *a, **k):
    _note(args)
    return _Done()


def _popen(args, *a, **k):
    _note(args)
    return _Done()


fake = types.ModuleType("subprocess")
fake.run, fake.Popen, fake.call, fake.check_call = _run, _popen, lambda *a, **k: 0, lambda *a, **k: 0
fake.check_output = lambda *a, **k: ""
fake.STDOUT, fake.PIPE, fake.DEVNULL = -2, -1, -3
fake.CalledProcessError = type("CalledProcessError", (Exception,), {})
sys.modules["subprocess"] = fake
_sleeps = [0]


def _sleep(s):
    _sleeps[0] += 1
    if _sleeps[0] > 20000:          # a wait on something the dry run cannot make true: stop here, the mattes seen so far stand
        raise _Stuck()


time.sleep = _sleep
_replace = os.replace            # kept for this script's own last write, the only file it writes
for name in ("replace", "rename", "remove", "unlink", "makedirs", "mkdir", "rmdir", "removedirs", "utime", "startfile", "system"):
    if hasattr(os, name):
        setattr(os, name, lambda *a, **k: None)
for name in ("copy", "copy2", "copyfile", "copytree", "move", "rmtree"):
    setattr(shutil, name, lambda *a, **k: None)


def _no_load(*a, **k):
    raise _Blocked()


importlib.util.spec_from_file_location = _no_load
_open = builtins.open


def _safe_open(f, mode="r", *a, **k):
    if any(c in mode for c in "wax+"):
        return _open(os.devnull, "w")
    return _open(f, mode, *a, **k)


builtins.open = _safe_open
src = _open(lane, encoding="utf-8").read()
ns = {"__name__": "__lane_plan__", "__file__": lane}
stopped = None
try:
    exec(compile(src, lane, "exec"), ns)
except BaseException as e:       # SystemExit, a wait cut short, a script it would load, anything: what was seen is still written
    stopped = type(e).__name__
finally:
    builtins.open = _open
with _open(out + ".tmp", "w", encoding="utf-8") as f:
    json.dump(calls, f, indent=0)
_replace(out + ".tmp", out)
