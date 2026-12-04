import json,sys
from pathlib import Path
ROOT=Path(r'C:\EmberEngineB');HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT/'build/video-cut/kael-potion-buff-20261204'))
from scoped_commit import commit
sha=commit('Recognize completed shared sprite batches before the normal launcher swap',{},
           [HERE/'publish_after_batch.py',ROOT/'build/video-cut/kael-potion-buff-20261204/publish_after_batch.py',HERE/'commit_launch_guard.py'])
(HERE/'launch-guard-commit.json').write_text(json.dumps({'commit':sha,'cookedByThisTask':False},indent=2),encoding='utf-8')
print(sha,flush=True)
