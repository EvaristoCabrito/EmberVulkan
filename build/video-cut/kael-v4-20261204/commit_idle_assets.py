"""Commit only the reviewed new idle files and its pending registry rows."""
import copy,json,sys
from pathlib import Path
ROOT=Path(r'C:\EmberEngineB');HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT/'build/video-cut/kael-potion-buff-20261204'))
from scoped_commit import commit
sys.path.insert(0,str(HERE))
from finish_idle import entries,read
assert read(HERE/'visual-review.json')['passed'] is True
items=entries()
def registry(data):
    d=json.loads(data)
    for row in items:
        row=copy.deepcopy(row);row.update(unused=True,pendingPackage=True)
        old=next((s for s in d['sets'] if s.get('set')==row['set']),None)
        if old is None:d['sets'].append(row)
        else:
            a={k:v for k,v in old.items() if k not in ['unused','pendingPackage']}
            b={k:v for k,v in row.items() if k not in ['unused','pendingPackage']}
            assert a==b,'Preserve a newer V4 registry entry'
    return (json.dumps(d,ensure_ascii=False,indent=1)+'\n').encode()
files=[p for p in (ROOT/'content/sprites/kael-v4').rglob('*') if p.is_file() and not p.name.endswith('.tmp')]
files += [HERE/p for p in ['finish_idle.py','publish_after_batch.py','commit_idle_assets.py','quality-proof.json','visual-review.json',
                          'pending-idle.json','pending-package-proof.json','video-matte-sprite-review.jpg',
                          'check_native_colors.py','native-color-proof.json','native-three-frames.jpg',
                          'review-native-0.jpg','review-native-75.jpg','review-native-142.jpg','whole-video-numbered.jpg']]
sha=commit('Add complete reviewed Kael V4 Frame Zero idle in all four qualities',{'content/sprite-overrides.json':registry},files)
(HERE/'assets-commit.json').write_text(json.dumps({'commit':sha,'spritesCooked':False},indent=2),encoding='utf-8')
print(sha,flush=True)
