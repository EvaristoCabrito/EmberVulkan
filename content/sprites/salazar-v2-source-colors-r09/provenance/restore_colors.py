from pathlib import Path
import json,copy,importlib.util,os
import numpy as np
from PIL import Image
from scipy import ndimage
from scipy.stats import spearmanr
R=Path.cwd();H=R/'build/video-cut/salazar-source-colors-20261204';T=R/'content/sprites/salazar-v2-source-colors-r09';OLD=R/'build/video-cut/salazar-new-20261203'
def module(name,path):
 s=importlib.util.spec_from_file_location(name,path);m=importlib.util.module_from_spec(s);s.loader.exec_module(m);return m
vs=module('video_sprite',R/'tools/scripts/sprites/video_sprite.py');align=module('source_mapping',OLD/'source_color_mapping.py')
def read(p):return json.loads(Path(p).read_text(encoding='utf-8'))
def write(p,v):Path(p).write_text(json.dumps(v,ensure_ascii=True,indent=1,allow_nan=True)+'\n',encoding='utf-8')
def source(c,k):return np.asarray(Image.open(R/c['src']/f'src-{k:04d}.png').convert('RGB')),np.asarray(Image.open(R/c['src']/f'alpha-{k:04d}.png').convert('L'))
def dynamic_origin(c,r,k,a,target):
 ys,xs=np.nonzero(a>128);ty,tx=np.nonzero(target[:,:,3]>128);gx=int(xs.min()-tx.min());gy=int(ys.min()-ty.min());w,h=r['nat'];scores=[]
 for y in range(gy-5,gy+6):
  for x in range(gx-4,gx+5):scores.append((float(np.mean((align.crop(a,x,y,w,h)[::4,::4].astype(float)-target[::4,::4,3])**2)),x,y))
 scores.sort();return [scores[0][1],scores[0][2]]
def verify_origin(rgb,a,target,origin):
 x,y=origin;h,w=target.shape[:2];p=align.crop(rgb,x,y,w,h);aa=align.crop(a,x,y,w,h);mask=(aa>=250)&(target[:,:,3]>=250)&(ndimage.distance_transform_edt(target[:,:,3]>=128)>8);ys,xs=np.nonzero(mask);step=max(1,len(ys)//2500);rho=[]
 for ch in range(3):
  usable=mask&(p[:,:,ch]>4)&(p[:,:,ch]<251)&(target[:,:,ch]>4)&(target[:,:,ch]<251)
  ys,xs=np.nonzero(usable);step=max(1,len(ys)//2500);ys,xs=ys[::step],xs[::step]
  assert len(ys)>100,('Insufficient unclipped source texture',ch,len(ys))
  v=float(spearmanr(p[ys,xs,ch],target[ys,xs,ch]).statistic);rho.append(v)
 assert all(np.isfinite(v) and v>.97 for v in rho),('Source alignment failed',origin,rho)
 return rho
def save_preserving(path,frame):
 if path.exists():assert np.array_equal(np.asarray(Image.open(path).convert('RGBA')),frame),('Existing draft differs; preserved',str(path))
 else:Image.fromarray(frame).save(path,compress_level=6)
color_fields=['colorMatch','exposure','flatLight','flatHair','flatRegions','hairMatch','postOutputLight','postReduceLight']
if __name__=='__main__':
 assert not (H/'finished.json').exists(),'Already finished: preserve existing version';T.mkdir(exist_ok=True)
 basefolder=R/'content/sprites/salazar-v2';basespec=read(basefolder/'cut.json');baseres=read(basefolder/'cut-result.json')['clips'];jobs=[]
 for c in basespec['clips']:
  folder=basefolder;rc=copy.deepcopy(c);result=copy.deepcopy(baseres[c['clip']])
  if c['clip']=='move':
   folder=R/'content/sprites/salazar-v2-walks-r04';rc=copy.deepcopy(next(x for x in read(folder/'cut.json')['clips'] if x['clip']=='move'));result=copy.deepcopy(read(folder/'cut-result.json')['clips']['move'])
  if c['clip']=='move-left':
   folder=R/'content/sprites/salazar-v2-new-20261203-r06';rc=copy.deepcopy(next(x for x in read(folder/'cut.json')['clips'] if x['clip']=='move-left'));result=copy.deepcopy(read(folder/'cut-result.json')['clips']['move-left'])
  jobs.append({'clip':rc,'result':result,'sourceSet':folder.name})
 folder=R/'content/sprites/salazar-v2-new-20261203-r06';jobs.append({'clip':copy.deepcopy(next(x for x in read(folder/'cut.json')['clips'] if x['clip']=='block')),'result':copy.deepcopy(read(folder/'cut-result.json')['clips']['block']),'sourceSet':folder.name})
 # The requested complete new walk first, then the rest of this same unit.
 jobs.sort(key=lambda j:(0 if j['clip']['clip']=='move-left' else 1 if j['clip']['clip']=='base' else 2))
 write(H/'input-snapshot.json',{'hero':'salazar','instruction':'Remove color correction from every Salazar video. Keep original source colors. No color matching, grading, exposure or light normalization. Preserve movements, cuts and timing. New left walk preserves the original source matte to restore the fine details lost by first cut.','jobs':jobs})
 spec=copy.deepcopy(basespec);spec['set']=T.name;spec['version']='r09-source-colors';spec['about']='User requested original video colors for ALL Salazar animations on 2026-12-04. No color grading, matching, exposure or normalization. Originals preserved. Source-aligned color restoration uses approved video_sprite.unmix and resize_premultiplied; existing Native geometry/timing retained. New left walk restores original source matte.';spec.pop('light',None);spec['preserveSourceColor']=True;spec['clips']=[]
 for j in jobs:
  c=copy.deepcopy(j['clip'])
  for key in color_fields:c.pop(key,None)
  c.update(flatLight=False,postOutputLight=False,postReduceLight=False,version='r09-source-colors',keepLoopFrames=True)
  if c['clip']=='move-left':c.update(edgeKey=False,edgeDefringe=False)
  spec['clips'].append(c)
 for key in color_fields:spec.pop(key,None)
 spec.update(flatLight=False,postOutputLight=False,postReduceLight=False)
 variants=[('',None),('-64-media',64),('-36-media',36),('-cine-media',None)];results={tag:read(T/f'cut-result{tag}.json') if (T/f'cut-result{tag}.json').exists() else {'clips':{}} for tag,_ in variants};proof=read(H/'color-proof.json') if (H/'color-proof.json').exists() else {};plates={}
 for tag,limit in variants:
  ss=copy.deepcopy(spec);ss['set']=T.name+tag;ss['result']='cut-result'+tag+'.json'
  if tag:
   for c in ss['clips']:c['scaleTo']=610
   if limit:ss['frameCount']=limit
  write(T/f'cut{tag}.json',ss)
 for ji,j in enumerate(jobs):
  if j['clip']['clip'] in proof:
   print('PRESERVED completed '+j['clip']['clip'],flush=True);continue
  c=j['clip'];r=j['result'];name=c['clip'];n=r['frames'];start=r.get('loopFirst',r['first']);assert n==r['last']-r['first']+1,(name,'existing motion needs explicit source map');assert all((R/c['src']/f'src-{k:04d}.png').exists() and (R/c['src']/f'alpha-{k:04d}.png').exists() for k in range(start,start+n)),(name,'source matte missing')
  dynamic=c['kind']=='walk' and c.get('floorRow') is None and not basespec.get('seamlessProcedure')
  mp=None if dynamic else align.mapping(c,r,basespec['figureUnits'])
  if mp:assert all(v>.97 for ck in mp['checks'] for v in ck['rankCorrelation']),(name,'alignment',mp)
  write(H/'status.json',dict(stage='restoring_original_colors',clip=name,clipDone=ji,clipTotal=len(jobs),done=0,total=n))
  # The approved background plate function; only background samples, no change to foreground color.
  if c['src'] not in plates:
   ids=sorted(set([start,start+n//2,start+n-1]));samples=[source(c,k) for k in ids];plates[c['src']]=vs.backdrop_plate(np.stack([v[0] for v in samples]),np.stack([v[1] for v in samples]))
  plate=plates[c['src']];nw,nh=r['nat'];scale=min(1,610/r['figurePx']);sw,sh=max(1,round(nw*scale)),max(1,round(nh*scale));maps={};folders={};alphas={};origins=[];minrho=1.0;opaquePixels=0;alphaReference='original source matte' if name=='move-left' else 'existing Native sprite'
  for tag,limit in variants:
   count=min(n,limit) if limit else n
   picks=list(range(n)) if count==n else [k*n//count for k in range(count)] if c['mode']=='loop' else [round(k*(n-1)/(count-1)) for k in range(count)]
   maps[tag]={v:k+1 for k,v in enumerate(picks)};folders[tag]=T/(name+'-r09-source-colors'+tag);folders[tag].mkdir(exist_ok=True);alphas[tag]=np.zeros((nh,nw) if not tag else (sh,sw),bool)
  for k in range(n):
   rgb,a=source(c,start+k);old=np.asarray(Image.open(R/r['pattern'].replace('{}',str(k+1))).convert('RGBA'));origin=dynamic_origin(c,r,k,a,old) if dynamic else mp['origin'];origins.append(origin)
   # Every frame independently proves that the photographic source texture is aligned to the existing pose.
   rho=verify_origin(rgb,a,old,origin);minrho=min(minrho,*rho);x,y=origin;photo=align.crop(rgb,x,y,nw,nh);aa=align.crop(a,x,y,nw,nh) if name=='move-left' else old[:,:,3];p=align.crop(plate,x,y,nw,nh);f=np.clip(vs.unmix(photo,aa,p)+.5,0,255).astype('uint8');assert np.array_equal(f[:,:,3],np.where(aa<8,0,aa).astype('uint8'));core=f[:,:,3]>=250;assert np.array_equal(f[:,:,:3][core],photo[core]),(name,k,'source color changed');opaquePixels+=int(core.sum());alphas['']|=f[:,:,3]>60;save_preserving(folders['']/f'{name}-{k+1}.png',f)
   if any(k in maps[tag] for tag,_ in variants if tag):
    small=np.clip(vs.resize_premultiplied(f.astype(np.float32),sw,sh)+.5,0,255).astype('uint8') if scale<1 else f
    for tag,_ in variants:
     if tag and k in maps[tag]:alphas[tag]|=small[:,:,3]>60;save_preserving(folders[tag]/f'{name}-{maps[tag][k]}.png',small)
   if (k+1)%20==0 or k==n-1:write(H/'status.json',dict(stage='restoring_original_colors',clip=name,clipDone=ji,clipTotal=len(jobs),done=k+1,total=n));print(f'{name}: {k+1}/{n}, source RGB exact; alignment {minrho:.6f}',flush=True)
  for tag,limit in variants:
   count=len(maps[tag]);rr=copy.deepcopy(r)
   for key in color_fields:rr.pop(key,None)
   rr['pattern']=(folders[tag]/(name+'-{}.png')).relative_to(R).as_posix();rr['frames']=count;rr['frameMs']=r['frameMs']*n/count;rr['sourceColors']={'sourceSet':j['sourceSet'],'sourcePatternBefore':r['pattern'],'colorCorrection':False,'opaqueRGBSourceExact':True,'sourceOpaquePixelsVerified':opaquePixels,'minimumTextureRankCorrelation':minrho,'origins':origins,'alphaReference':alphaReference,'method':'Original photographic source RGB; approved unmix only for background separation. No grading, matching, exposure, flatLight or post-normalization.'}
   if tag:
    u=r['box']['w']/sw;sole=r['nat'][1]-1-r['box']['foot']/(r['box']['w']/nw);soleout=(sole+.5)*sh/nh-.5;rr.update(nat=[sw,sh],box={'w':r['box']['w'],'h':round(sh*u,5),'foot':round((sh-1-soleout)*u,5)},scaledTo=round(r['figurePx']*sh/nh,1));rr.pop('frameCountFrom',None)
    if count<n:rr['frameCountFrom']=n
   ys,xs=np.nonzero(alphas[tag]);rr['crop']=[int(xs.min()),int(ys.min()),int(xs.max()-xs.min()+1),int(ys.max()-ys.min()+1)];rr.pop('loopCheck',None);results[tag]['clips'][name]=rr;write(T/f'cut-result{tag}.json',results[tag])
  proof[name]={'video':c['video'],'first':r['first'],'last':r['last'],'frames':n,'frameMs':r['frameMs'],'opaqueRGBSourceExact':True,'opaquePixelsVerified':opaquePixels,'minimumTextureRankCorrelation':minrho,'originalAlpha':alphaReference,'originFixed':not dynamic,'mapping':mp};write(H/'color-proof.json',proof)
 write(H/'finished.json',{'clips':len(jobs),'NativeFrames':sum(v['frames'] for v in proof.values()),'allOpaquePixelsSourceExact':True,'runtimeChanged':False,'cooked':False});write(H/'status.json',dict(stage='complete',clipDone=len(jobs),clipTotal=len(jobs)));print('ALL SOURCE COLORS RESTORED',flush=True)
