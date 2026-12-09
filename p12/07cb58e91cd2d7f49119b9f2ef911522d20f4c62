"""Writes content/tree-trunks.json: for every tree decoration in the editor catalog (id matching (^|-)tree(-|$)), the foot of its
trunk in the model's own units (the mean x, z of the lowest 3% of its vertices), so MapStage::placeModels puts the TRUNK on the hex
and not the middle of the model's box (the user, 2026-12-07: "some of the trees are no centered on their hexes"). A piece lower than
2 model units (a log lying down, a stump) is left out: it keeps the box's middle.
EXTRA: the standing dead trees whose ids do not say "tree" (the Bosque Morto v02 kit and Wisp Forest Revisited's, as Ashen Forest
Crossing 018 uses them; the user, 2026-12-08, on a picture of that map: "todas essas arvores precisam ficar centradas em seus
hexes": their trunks stood up to 0.7 of a hex off the hex they block)."""
import json, re, struct, sys
import numpy as np

def nodemat(n):
    if 'matrix' in n: return np.array(n['matrix']).reshape(4, 4).T
    M = np.eye(4); t = n.get('translation', [0, 0, 0]); x, y, z, w = n.get('rotation', [0, 0, 0, 1]); s = n.get('scale', [1, 1, 1])
    R = np.array([[1-2*(y*y+z*z), 2*(x*y-z*w), 2*(x*z+y*w)], [2*(x*y+z*w), 1-2*(x*x+z*z), 2*(y*z-x*w)], [2*(x*z-y*w), 2*(y*z+x*w), 1-2*(x*x+y*y)]])
    M[:3, :3] = R * np.array(s); M[:3, 3] = t; return M

def points(path):
    b = open(path, 'rb').read(); l = struct.unpack('<I', b[12:16])[0]; js = json.loads(b[20:20+l]); off = 20 + l
    bl = struct.unpack('<I', b[off:off+4])[0]; bn = b[off+8:off+8+bl]; pts = []
    def visit(i, P):
        n = js['nodes'][i]; M = P @ nodemat(n)
        if 'mesh' in n:
            for pr in js['meshes'][n['mesh']]['primitives']:
                a = js['accessors'][pr['attributes']['POSITION']]; bv = js['bufferViews'][a['bufferView']]
                o = bv.get('byteOffset', 0) + a.get('byteOffset', 0); st = bv.get('byteStride', 12)
                arr = np.frombuffer(bn, dtype=np.float32, count=a['count']*st//4, offset=o).reshape(-1, st//4)[:, :3]
                pts.append((np.c_[arr, np.ones(len(arr))] @ M.T)[:, :3])
        for c in n.get('children', []): visit(c, M)
    for r in js['scenes'][js.get('scene', 0)]['nodes']: visit(r, np.eye(4))
    return np.vstack(pts)

def modelFile(game):
    import glob, os
    rel = game[len('/game/'):]
    if rel.startswith('ember/') and os.path.exists('content/models/' + rel[len('ember/'):]): return 'content/models/' + rel[len('ember/'):]
    found = sorted(glob.glob('build/meshes/src-v*/' + rel), key=lambda s: int(re.search(r'src-v(\d+)', s).group(1)))
    return found[-1] if found else 'content/models/' + rel

EXTRA = {'ember-bosque-morto-v02-old-oak', 'ember-bosque-morto-v02-wide-beech', 'ember-bosque-morto-v02-tall-ash',
         'ember-bosque-morto-v02-broken-snag', 'ember-bosque-morto-v02-forked-elm', 'ember-wisp-revisited-lightning-split-v02',
         'ember-wisp-revisited-giant-dead-oak-v02', 'ember-wisp-revisited-uprooted-leaning-v03', 'ember-wisp-revisited-root-arch-v02'}
cat = json.load(open('content/data/editor-catalog.json', encoding='utf-8'))['decorations']
out = {}
for k, v in sorted(cat.items()):
    if not (re.search(r'(^|-)tree(-|$)', k) or k in EXTRA) or not v.get('model'): continue
    f = modelFile(v['model']['file'])
    try: P = points(f)
    except Exception as e: print('skip', k, f, e); continue
    y0 = P[:, 1].min(); h = P[:, 1].max() - y0
    if h < 2.0: print('lying/low, box middle kept:', k, round(h, 2)); continue
    base = P[P[:, 1] < y0 + 0.03 * h]
    out[k] = {'x': round(float(base[:, 0].mean()), 4), 'z': round(float(base[:, 2].mean()), 4)}
    print(k, out[k])
json.dump({'about': __doc__.strip(), 'trunks': out}, open('content/tree-trunks.json', 'w', encoding='utf-8'), indent=1, ensure_ascii=False)
print(len(out), 'trees written')
