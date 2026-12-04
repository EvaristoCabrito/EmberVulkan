"""The approved natural r07 cut, complete videos, all qualities. No cook or global apply."""
import copy,hashlib,json,runpy,sys,time
from pathlib import Path
import numpy as np
from PIL import Image

ROOT=Path(r'C:\EmberEngineB');HERE=Path(__file__).resolve().parent
DEST=ROOT/'content/sprites/kael-v3-potion-buff-natural-r07'
sys.path.insert(0,str(ROOT/'tools/scripts/sprites'))
import source_screen_key

def status(stage,**fields):
    data=dict(stage=stage,**fields)
    (HERE/'approved-status.json').write_text(json.dumps(data,indent=2),encoding='utf-8')
    print(data,flush=True)

# Immutable, content-addressed copies of the exact approved RGBA. Reuse them for
# the quality cuts; no repeated fitting and no different result between qualities.
original=source_screen_key.source_screen_key
cache=HERE/'approved-r07-rgba-cache';cache.mkdir(exist_ok=True)
signature=hashlib.sha256((ROOT/'tools/scripts/sprites/source_screen_key.py').read_bytes()
                         +(ROOT/'tools/scripts/sprites/video_sprite.py').read_bytes()).digest()
def cached(rgb,alpha,key,edge_key):
    digest=hashlib.sha256(signature+json.dumps(key,sort_keys=True).encode()+rgb.tobytes()+alpha.tobytes()).hexdigest()
    path=cache/f'{digest}.png'
    if path.exists():
        return np.asarray(Image.open(path).convert('RGBA')).astype(np.float32)
    rgba=original(rgb,alpha,key,edge_key)
    Image.fromarray(rgba.astype('uint8')).save(path)
    status('extracting_approved_magic',completed=len(list(cache.glob('*.png'))),total=94)
    return rgba
source_screen_key.source_screen_key=cached

def main():
    decision=json.loads((HERE/'review-decision.json').read_text())
    assert decision.get('approvedReference')=='gold-core-test-r07/dark-25.png'
    spec=json.loads((ROOT/'content/sprites/kael-v3-potion-buff-r01/cut.json').read_text())
    spec['set']='kael-v3-potion-buff-natural-r07';spec['version']='natural-r07'
    spec['about']='User approved natural r07 extraction 2026-12-04. Complete 0-93 videos; original light and colours; no grade. Potion = item use; nonDamageSkill = buffs/debuffs.'
    for c in spec['clips']:
        assert c['first']==0 and c['last']==93
        assert not any(k in c for k in ['colorMatch','exposure','flatLight'])
        if c['pose']=='nonDamageSkill':
            c['lightKey']=dict(frames=[0,93],sourceScreen=dict(wallSamples=[[0,0,500,700],[1450,0,1920,700]],bodyFloor=1060))
    DEST.mkdir(exist_ok=True)
    variants=[('cut.json','',None),('cut-64-media.json','media64-',64),
              ('cut-36-media.json','media36-',36),('cut-cine-media.json','cine-',None)]
    for filename,prefix,count in variants:
        d=copy.deepcopy(spec)
        if prefix:
            tag='cine-media' if prefix=='cine-' else f'{count}-media'
            d['set']+='-'+tag;d['version']=prefix+'natural-r07';d['result']=f'cut-result-{tag}.json'
            for c in d['clips']:c['scaleTo']=610
            if count:d['frameCount']=count
        path=DEST/filename
        if path.exists():
            assert json.loads(path.read_text())==d,'Preserve existing version; do not replace a changed spec'
        else:path.write_text(json.dumps(d,indent=2),encoding='utf-8')
        result=DEST/d.get('result','cut-result.json')
        if result.exists():
            existing=json.loads(result.read_text())['clips']
            if all(c['clip'] in existing for c in d['clips']):
                status('quality_already_complete',quality=filename);continue
        status('cutting_approved',quality=filename)
        sys.argv=[str(ROOT/'tools/scripts/sprites/video_sprite.py'),str(path)]
        runpy.run_path(sys.argv[0],run_name='__main__')
    validation={}
    for filename,count in [('cut-result.json',94),('cut-result-64-media.json',64),
                            ('cut-result-36-media.json',36),('cut-result-cine-media.json',94)]:
        for name,p in json.loads((DEST/filename).read_text())['clips'].items():
            assert p['first']==0 and p['last']==93 and p['frames']==count
            assert abs(count*p['frameMs']-94*1000/24)<.01
            for i in range(1,count+1):
                with Image.open(ROOT/p['pattern'].format(i)) as im:
                    assert im.mode=='RGBA' and im.getchannel('A').getbbox()
            validation[f'{filename}/{name}']=dict(frames=count,durationMs=count*p['frameMs'],emptyFrames=0)
    (HERE/'approved-quality-validation.json').write_text(json.dumps(validation,indent=2))
    status('approved_cuts_complete_not_applied',qualities=4,sourceFrames='0-93',curveApplied=False,cooked=False)

if __name__=='__main__':main()
