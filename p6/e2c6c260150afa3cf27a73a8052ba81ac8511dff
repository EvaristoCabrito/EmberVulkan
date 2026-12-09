from pathlib import Path
import importlib.util,json
import numpy as np
from PIL import Image,ImageDraw
R=Path.cwd();H=R/'build/video-cut/salazar-new-20261203';s=importlib.util.spec_from_file_location('vs',R/'tools/scripts/sprites/video_sprite.py');m=importlib.util.module_from_spec(s);s.loader.exec_module(m)
def clean(f):
 h,w=f.shape[:2];sx=w/642;sy=h/937;yy,xx=np.mgrid[:h,:w];out=f.copy();plate=np.full((h,w,3),190,dtype=np.float32)
 areas=[('robe',5,5,(xx>=160*sx)&(yy>=330*sy)),('boots',6,6,(xx>=180*sx)&(yy>=825*sy)&(xx<430*sx)),('staff',3,4,(xx<165*sx)&~((yy>245*sy)&(yy<355*sy)))]
 for label,reach,inside,mask in areas:
  g=np.clip(m.edge_defringe(f,plate,dict(reach=max(1,round(reach*sy)),inside=max(1,round(inside*sy)))),0,255).astype('uint8');out[mask]=g[mask]
 return out
if __name__=='__main__':
 r=json.loads((R/'content/sprites/salazar-v2-new-20261203-r06/cut-result.json').read_text())['clips']['move-left'];f=np.asarray(Image.open(R/r['pattern'].replace('{}','72')).convert('RGBA'));g=clean(f);out=Image.new('RGB',(1284,967),(24,24,24));d=ImageDraw.Draw(out)
 for col,a in enumerate([f,g]):
  bg=Image.new('RGBA',(642,937),(24,24,24,255));bg.alpha_composite(Image.fromarray(a));out.paste(bg.convert('RGB'),(col*642,30));d.text((col*642+8,8),['ANTES','CORRECAO LOCAL'][col],fill='white')
 out.save(H/'fringe-local-before-after.png')
