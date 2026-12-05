"""Verify native opaque pixels against the actual source, allowing only the fixed crop translation."""
import json
from pathlib import Path
import numpy as np
from PIL import Image
from scipy import ndimage
ROOT=Path(r'C:\EmberEngineB');HERE=Path(__file__).resolve().parent
r=json.loads((ROOT/'content/sprites/kael-v4-fringe-r02/cut-result.json').read_text(encoding='utf-8'))['clips']['base']
def native(i):return np.asarray(Image.open(ROOT/r['pattern'].replace('{}',str(i+1))).convert('RGBA'))
first=native(0);src=np.asarray(Image.open(ROOT/'build/video-cut/kael-v4-20261204/idle/src-0000.png').convert('RGB'));alpha=np.asarray(Image.open(ROOT/'build/video-cut/kael-v4-20261204/idle/alpha-0000.png'))
sy,sx=np.nonzero(alpha==255);ny,nx=np.nonzero(first[...,3]==255)
guessx=int(sx.min()-nx.min());guessy=int(sy.min()-ny.min())
mask=ndimage.binary_erosion(first[...,3]==255,iterations=8);py,px=np.nonzero(mask)
step=max(1,len(px)//2000);px=px[::step];py=py[::step]
best=None
for dy in range(guessy-12,guessy+13):
    for dx in range(guessx-12,guessx+13):
        if min(px.min()+dx,py.min()+dy)<0 or px.max()+dx>=src.shape[1] or py.max()+dy>=src.shape[0]:continue
        gap=float(np.abs(first[py,px,:3].astype('int16')-src[py+dy,px+dx].astype('int16')).mean())
        if best is None or gap<best[0]:best=(gap,dx,dy)
assert best is not None and best[0]==0,best
_,dx,dy=best;total=changed=0;reports=[]
for i in range(143):
    n=native(i);s=np.asarray(Image.open(ROOT/'build/video-cut/kael-v4-20261204/idle'/f'src-{i:04d}.png').convert('RGB'));a=np.asarray(Image.open(ROOT/'build/video-cut/kael-v4-20261204/idle'/f'alpha-{i:04d}.png'))
    yy,xx=np.nonzero(n[...,3]==255);good=(xx+dx>=0)&(yy+dy>=0)&(xx+dx<s.shape[1])&(yy+dy<s.shape[0]);xx=xx[good];yy=yy[good]
    good=a[yy+dy,xx+dx]==255;xx=xx[good];yy=yy[good]
    bad=int(np.any(n[yy,xx,:3]!=s[yy+dy,xx+dx],axis=1).sum());total+=len(xx);changed+=bad
    reports.append(dict(frame=i,opaquePixels=len(xx),changedPixels=bad))
assert changed==0,changed
proof=dict(nativeFrames=143,fixedSourceOffset=[dx,dy],opaquePixelsCompared=total,changedOpaquePixels=changed,
           originalColorsPreserved=True,perFrame=reports)
(HERE/'native-color-proof.json').write_text(json.dumps(proof,indent=1),encoding='utf-8')
print(json.dumps({k:v for k,v in proof.items() if k!='perFrame'}),flush=True)
