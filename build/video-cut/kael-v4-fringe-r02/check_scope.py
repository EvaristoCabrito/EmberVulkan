import json
from pathlib import Path
import numpy as np
from PIL import Image
from scipy import ndimage
ROOT=Path(r'C:\EmberEngineB');HERE=Path(__file__).resolve().parent
reports=[];outside=inside=before=after=0
for i in range(143):
    a=np.asarray(Image.open(ROOT/'content/sprites/kael-v4/base-r01'/f'base-{i+1}.png').convert('RGBA'))
    b=np.asarray(Image.open(ROOT/'content/sprites/kael-v4-fringe-r02/base-r02'/f'base-{i+1}.png').convert('RGBA'))
    assert a.shape==b.shape
    delta=np.any(a!=b,axis=-1)
    outer=int(delta[430:].sum());outside+=outer
    core=ndimage.binary_erosion(a[...,3]>=128,iterations=6)
    inner=int((delta&core).sum());inside+=inner
    band=(a[...,3]>16)&~ndimage.binary_erosion(a[...,3]>=128,iterations=3)
    band[430:]=False
    def light_edge(im):
        rgb=im[...,:3].astype('float32')
        return int((band&(im[...,3]>16)&(rgb.mean(-1)>180)&((rgb.max(-1)-rgb.min(-1))<24)).sum())
    x=light_edge(a);y=light_edge(b);before+=x;after+=y
    reports.append(dict(frame=i,brightNeutralEdgeBefore=x,brightNeutralEdgeAfter=y,changedOutsideUpperRegion=outer,changedDeepBodyPixels=inner))
assert outside==0 and inside==0
proof=dict(frames=143,changedOutsideUpperRegion=outside,changedDeepBodyPixels=inside,
           brightNeutralEdgeBefore=before,brightNeutralEdgeAfter=after,
           brightEdgeReductionPercent=round(100*(before-after)/before,2),perFrame=reports)
(HERE/'edge-scope-proof.json').write_text(json.dumps(proof,indent=1),encoding='utf-8')
print(json.dumps({k:v for k,v in proof.items() if k!='perFrame'}),flush=True)
