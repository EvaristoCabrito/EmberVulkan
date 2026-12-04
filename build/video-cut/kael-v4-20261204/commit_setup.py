import runpy,sys,json
from pathlib import Path
ROOT=Path(r'C:\EmberEngineB');HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT/'build/video-cut/kael-potion-buff-20261204'))
from scoped_commit import commit
m=runpy.run_path(str(HERE/'setup_v4.py'))
transforms={}
for file,kind in m['JSON_FILES'].items():
    transforms[file]=lambda data,kind=kind:m['json_change'](data,kind)
for file,kind in m['CODE_FILES'].items():
    transforms[file]=lambda data,kind=kind:m['code_change'](data,kind)
files=[ROOT/'content/data/kael-v1-frozen-20261204.json',ROOT/'content/data/kael-v1-frozen-sets-20261204.json',ROOT/'content/data/kael-v4-poses.json',
       HERE/'setup_v4.py',HERE/'commit_setup.py',HERE/'finish_idle.py',HERE/'publish_after_batch.py',HERE/'source-scan.json',HERE/'version-plan.json']
files += [HERE/'check_publication_orders.py',ROOT/'build/video-cut/kael-potion-buff-20261204/publish_after_batch.py']
files += [ROOT/'content/sprites/kael-v4'/name for name in ['cut.json','cut-64-media.json','cut-36-media.json','version-policy.json']]
sha=commit('Preserve current Kael as selectable V1 and prepare V4 with all inherited moves',transforms,files)
(HERE/'setup-commit.json').write_text(json.dumps({'commit':sha,'spritesCooked':False},indent=2))
print(sha,flush=True)
