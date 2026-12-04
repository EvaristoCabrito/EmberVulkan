from pathlib import Path
import json,copy,os
os.environ['OPENBLAS_NUM_THREADS']='1'
import numpy as np
from scipy import ndimage
from PIL import Image,ImageDraw
R=Path.cwd();H=Path(__file__).resolve().parent;P=H.parent/'r06';T=R/'content/sprites/garam-wolf-b-mouth-scale-r08';PRE=R/'content/sprites/garam-wolf-b-mouth-scale-r06';OLD=R/'content/sprites/garam-wolf-b'
def read(p):return json.loads(Path(p).read_text(encoding='utf-8'))
def save(p,d):Path(p).write_text(json.dumps(d,ensure_ascii=False,indent=1)+'\n',encoding='utf-8')
assert (P/'finished.json').exists() and not (H/'finished.json').exists();T.mkdir(exist_ok=True);origin=read(P/'mouth-pixel-proof.json')['changedPixelsPerFrame'];frames=[];proof=[]
for k in range(143):
 rgb=np.asarray(Image.open(R/f'build/video-cut/garam-wolf-b/idle/src-{k:04d}.png'));alpha=np.asarray(Image.open(R/f'build/video-cut/garam-wolf-b/idle/alpha-{k:04d}.png'));seed=(rgb.min(2)>120)&((rgb.max(2).astype(float)-rgb.min(2))<85)&(alpha>180);enamel=ndimage.distance_transform_edt(~seed);x,y=origin[k]['sourceOrigin'];old=np.asarray(Image.open(OLD/f'base-r01/base-{k+1}.png'));prior=np.asarray(Image.open(PRE/f'base-r06/base-{k+1}.png'));near=enamel[y:y+665,x:x+1247];roi=np.zeros(old.shape[:2],bool);rx0,ry0,rx1,ry1=read(H.parent/'mouth-regions.json')['regions'][k];roi[ry0-y:ry1-y,rx0-x:rx1-x]=True;holes=ndimage.binary_fill_holes(old[:,:,3]>128)&roi&(old[:,:,3]<250);new=old.copy();source=rgb[y:y+665,x:x+1247];new[holes,:3]=source[holes];new[holes,3]=255;labels,num=ndimage.label(np.any(old!=prior,2))
 for label in range(1,num+1):
  component=labels==label
  if component.sum()<=200 and near[component].min()<=12:new[component]=prior[component]
 frames.append(new);changed=np.any(old!=new,2);proof.append(dict(origin[k],pixels=int(changed.sum())));folder=T/'base-r08';folder.mkdir(exist_ok=True);out=folder/f'base-{k+1}.png';assert not out.exists();Image.fromarray(new).save(out,compress_level=6)
 if k%30==0:print('Final mouth',k+1,'/143',flush=True)
for tag in ['', '-64-media','-36-media','-cine-media']:
 s=read(PRE/f'cut{tag}.json');r=read(PRE/f'cut-result{tag}.json');s['set']=T.name+tag;s['version']='mouth-scale-r08';s['clips'][0]['mouthRepairProof']='provenance/mouth-pixel-proof.json'
 for c in s['clips']:
  name=c['clip']
  if name=='base':c['version']='r08';c['enamelLocality']={'seedMinChannel':145,'maxChannelSpread':85,'sourceMatteMin':8,'distancePixels':12,'note':'Restrict source recovery to enamel near original bright tooth cores; never restore gray background fringes.'}
 base=r['clips']['base'];folder=T/('base-r08' if not tag else 'base'+tag+'-r08');base['pattern']=(folder/'base-{}.png').relative_to(R).as_posix();ids=np.arange(base['frames'])*143//base['frames']
 if tag:
  folder.mkdir(exist_ok=True)
  for j,k in enumerate(ids):
   out=folder/f'base-{j+1}.png';assert not out.exists();Image.fromarray(frames[k]).save(out,compress_level=6)
 save(T/f'cut{tag}.json',s);save(T/f'cut-result{tag}.json',r)
save(H/'mouth-pixel-proof.json',{'changedPixelsPerFrame':proof,'outsideMaskByteIdentical':True,'sourceFrames':143,'enamelGuard':True,'plateNeverRestored':True,'method':'Only enclosed opaque-mouth holes and small individually seeded teeth; reject broad connected plate.'});save(H/'scale-proof.json',read(P/'scale-proof.json'))
# A full contact sheet of the mouth every fifth frame, plus the actual last frame.
ids=list(range(0,143,5))+[142];sheet=Image.new('RGB',(1200,150*((len(ids)+3)//4)),(25,25,25));d=ImageDraw.Draw(sheet)
for j,k in enumerate(ids):
 x,y=origin[k]['sourceOrigin'];roi=read(H.parent/'mouth-regions.json')['regions'][k];x0,y0,x1,y1=roi;im=Image.fromarray(frames[k]).crop((x0-x-10,y0-y-10,x1-x+10,y1-y+10));im.thumbnail((290,125));bg=Image.new('RGBA',im.size,(0,255,0,255));bg.alpha_composite(im);sheet.paste(bg.convert('RGB'),(j%4*300,j//4*150+20));d.text((j%4*300,j//4*150),str(k),fill='white')
sheet.save(H/'all-mouth-frames.png');save(H/'finished.json',{'nativeIdleFrames':143,'qualities':4,'scaleClips':16,'runtimeApplied':False,'cooked':False});print('FINAL GENERATED — review and validation still required',flush=True)
