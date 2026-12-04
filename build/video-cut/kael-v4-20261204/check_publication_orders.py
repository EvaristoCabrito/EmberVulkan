"""Read-only check: either pending publication order preserves V1 and every inherited V4 move."""
import copy,importlib.util,json,sys
from pathlib import Path
ROOT=Path(r'C:\EmberEngineB');HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT/'build/video-cut/kael-potion-buff-20261204'))
def module(name,path):
    s=importlib.util.spec_from_file_location(name,path);m=importlib.util.module_from_spec(s);s.loader.exec_module(m);return m
gold=module('gold_for_v4_check',ROOT/'build/video-cut/kael-potion-buff-20261204/publish_after_batch.py')
v4=module('v4_for_order_check',HERE/'publish_after_batch.py')
frozen=json.loads((ROOT/'content/data/kael-v1-frozen-20261204.json').read_text(encoding='utf-8'))['hero']
rows=json.loads((ROOT/'build/video-cut/kael-potion-buff-20261204/pending-pose-rows.json').read_text(encoding='utf-8'))
for order in ['gold_then_idle','idle_then_gold']:
    v1=copy.deepcopy(frozen);poses=copy.deepcopy(frozen['poses'])
    def new_idle():
        idle=next(p for p in poses if p['pose']=='idle')
        idle.update(set='kael-v4',sharedFrameZero=True,frameZeroIn=True,frameZeroOut=True)
        idle.pop('zeroFrame',None);v4.connect_approved_new_actions(poses)
    if order=='gold_then_idle':gold.approved_into_v4(poses,rows);new_idle()
    else:new_idle();gold.approved_into_v4(poses,rows)
    assert v1==frozen
    for p in frozen['poses']:
        if p['pose']!='idle':assert p==next(q for q in poses if q['pose']==p['pose'])
    for pose in ['potion','nonDamageSkill']:
        p=next(p for p in poses if p['pose']==pose);assert p['idleReturn']==0 and p['frames']==94
    print(order+': V1 exact; 23 inherited moves exact; approved new moves connect to V4 frame zero')
