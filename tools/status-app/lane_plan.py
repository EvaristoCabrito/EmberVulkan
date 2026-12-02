"""A matte lane's list, by a dry run of the lane itself (the status app's reader calls it every 2 minutes for a lane that has a
<lane>.plan.json beside it, such as build/video-cut/fila-mc.py): the lane's own code decides what it would matte and in what order (what
it reads from other files included, like the Voss videos another session added to achados-20261129.json at 7:58 PM, which the list
written by hand at 3:26 PM missed). Nothing is run: every subprocess call is caught and only video_matte.py calls are written down;
every file the lane would write goes nowhere; waits return at once. The mattes already whole are skipped by the lane's own check, so the
list is what is still in line.

    python -I tools/status-app/lane_plan.py <lane.py> <out.json>
"""
import builtins
import json
import os
import sys
import time
import types

lane, out = sys.argv[1], sys.argv[2]
calls = []


class _Done:
    returncode = 0
    stdout = ""
    stderr = ""


def _run(args, *a, **k):
    if isinstance(args, (list, tuple)):
        s = [str(x) for x in args]
        j = next((i for i, x in enumerate(s) if x.replace("\\", "/").endswith("video_matte.py")), None)
        if j is not None and len(s) > j + 4:
            calls.append({"video": s[j + 1], "out": s[j + 2], "first": int(s[j + 3]), "last": int(s[j + 4])})
    return _Done()


fake = types.ModuleType("subprocess")
fake.run, fake.STDOUT, fake.PIPE, fake.DEVNULL = _run, -2, -1, -3
fake.Popen = None
sys.modules["subprocess"] = fake
time.sleep = lambda s: None
_open = builtins.open


def _safe_open(f, mode="r", *a, **k):
    if any(c in mode for c in "wax+"):
        return _open(os.devnull, "w")
    return _open(f, mode, *a, **k)


builtins.open = _safe_open
src = _open(lane, encoding="utf-8").read()
ns = {"__name__": "__lane_plan__", "__file__": lane}
try:
    exec(compile(src, lane, "exec"), ns)
finally:
    builtins.open = _open
with _open(out + ".tmp", "w", encoding="utf-8") as f:
    json.dump(calls, f, indent=0)
os.replace(out + ".tmp", out)
