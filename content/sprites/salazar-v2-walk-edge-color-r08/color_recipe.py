from pathlib import Path
import importlib.util,json,copy
import numpy as np
from PIL import Image
R=Path.cwd();H=R/'build/video-cut/salazar-new-20261203';S=R/'content/sprites/salazar-v2-new-20261203-r06';T=R/'content/sprites/salazar-v2-walk-edge-color-r08'
s=importlib.util.spec_from_file_location('vs',R/'tools/scripts/sprites/video_sprite.py');m=importlib.util.module_from_spec(s);s.loader.exec_module(m)
def clean(f):
 h,w=f.shape[:2];sx=w/642;sy=h/937;yy,xx=np.mgrid[:h,:w];near=m.edge_from_figure(f,solid=250,reach=max(1,round(4*sy)));g=f.copy();mask=((xx>=160*sx)&(yy>=330*sy))|((xx<165*sx)&~((yy>245*sy)&(yy<355*sy)));mask &= ~((xx>=300*sx)&(xx<=470*sx)&(yy>=365*sy)&(yy<=575*sy));mask &= (f[:,:,3]>0)&(f[:,:,3]<250)
 a=f[:,:,:3].astype(float);b=near[:,:,:3].astype(float);strength=np.clip((a.mean(2)-b.mean(2)-15)/35,0,1)*.5;delta=np.maximum(a-b,0)*strength[:,:,None];g[:,:,:3][mask]=np.round(a-delta).clip(0,255).astype('uint8')[mask];return g
if __name__=='__main__':
 T.mkdir(exist_ok=True);assert not (T/'cut.json').exists();proof={}
 for tag in ['', '-64-media','-36-media','-cine-media']:
  spec=json.loads((S/f'cut{tag}.json').read_text(encoding='utf-8'));result=json.loads((S/f'cut-result{tag}.json').read_text(encoding='utf-8'));c=next(c for c in spec['clips'] if c['clip']=='move-left');r=copy.deepcopy(result['clips']['move-left']);prior=r['pattern'];folder=T/('move-left-r08'+(tag or '-native'));folder.mkdir(exist_ok=False);changes=[]
  for i in range(1,r['frames']+1):
   f=np.asarray(Image.open(R/prior.replace('{}',str(i))).convert('RGBA'));g=clean(f);assert np.array_equal(f[:,:,3],g[:,:,3]);assert np.array_equal(f[f[:,:,3]>=250],g[f[:,:,3]>=250]);assert np.all(g[:,:,:3]<=f[:,:,:3]);changes.append(int(np.any(g!=f,axis=2).sum()));Image.fromarray(g).save(folder/f'move-left-{i}.png')
   if i%20==0:print(f'{tag or "Native"}: {i}/{r["frames"]}; alpha IDENTICAL',flush=True)
  r['pattern']=(folder/'move-left-{}.png').relative_to(R).as_posix();r['edgeColorOnly']={'sourcePattern':prior,'alphaIdenticalEveryFrame':True,'opaquePixelsIdenticalEveryFrame':True,'geometryTimingOrderIdentical':True,'changedPixelsRange':[min(changes),max(changes)],'recipe':'color_recipe.py','method':'video_sprite.edge_from_figure as color reference only; continuously limited pale-edge RGB reduction; no alpha change, no new bright pixels, no temporal blending; face/hair/hands excluded'}
  ls=importlib.util.spec_from_file_location('ml',R/'tools/scripts/sprites/maior_loop.py');ml=importlib.util.module_from_spec(ls);ls.loader.exec_module(ml);r['loopCheck']=ml.loop_check([np.asarray(Image.open(folder/f'move-left-{i}.png'))[::2,::2] for i in range(1,r['frames']+1)]);proof[tag or 'Native']={'frames':r['frames'],'frameMs':r['frameMs'],'loopCheck':r['loopCheck'],'correction':r['edgeColorOnly']};print(json.dumps(proof[tag or 'Native']),flush=True)
  spec['set']=T.name+tag;spec['version']='r08'+tag;spec['clips']=[dict(c,version='r08'+(tag or '-native'))];spec['about']='Requested color-only correction of Salazar left walk. r07 rejected: altered alpha caused fringe/staff flicker. r08 uses original r06 alpha, every pixel, every frame. Output recipe in color_recipe.py.';(T/f'cut{tag}.json').write_text(json.dumps(spec,indent=1,ensure_ascii=True)+'\n');result['clips']={'move-left':r};(T/f'cut-result{tag}.json').write_text(json.dumps(result,indent=1,ensure_ascii=True)+'\n')
 (H/'fringe-r08-proof.json').write_text(json.dumps(proof,indent=1)+'\n')
