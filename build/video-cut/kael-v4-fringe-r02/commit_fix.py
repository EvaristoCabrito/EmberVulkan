import copy,json,sys
from pathlib import Path
ROOT=Path(r'C:\EmberEngineB');HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT/'build/video-cut/kael-potion-buff-20261204'))
from scoped_commit import commit
sys.path.insert(0,str(HERE))
from finish_idle import entries,read
assert read(HERE/'visual-review.json')['passed'] is True
assert read(HERE/'edge-scope-proof.json')['changedOutsideUpperRegion']==0
items=entries()
def registry(data):
    d=json.loads(data)
    for row in items:
        row=copy.deepcopy(row);row.update(unused=True,pendingPackage=True)
        old=next((s for s in d['sets'] if s.get('set')==row['set']),None)
        if old is None:d['sets'].append(row)
        else:assert old==row,'Preserve a newer correction'
    return (json.dumps(d,ensure_ascii=False,indent=1)+'\n').encode()
files=[p for p in (ROOT/'content/sprites/kael-v4-fringe-r02').rglob('*') if p.is_file() and not p.name.endswith('.tmp')]
names=['prepare.py','prepare_checks.py','finish_idle.py','publish_after_batch.py','check_edge.py','check_native_colors.py',
       'check_scope.py','commit_fix.py','trial-profile.json','quality-proof.json','native-color-proof.json','edge-scope-proof.json',
       'visual-review.json','pending-idle.json','pending-package-proof.json','before-after.jpg','worst-turn-frames.jpg',
       'weapon-preservation-check.jpg','video-matte-sprite-review.jpg','turn-closeup.mp4']
files += [HERE/name for name in names]
sha=commit('Clean studio-white fringe on Kael V4 idle hair and shoulders only',{'content/sprite-overrides.json':registry},files)
(HERE/'assets-commit.json').write_text(json.dumps({'commit':sha,'spritesCooked':False},indent=2),encoding='utf-8')
print(sha,flush=True)
