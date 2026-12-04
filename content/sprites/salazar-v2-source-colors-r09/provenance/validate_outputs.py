from pathlib import Path
import json,importlib.util
import numpy as np
from PIL import Image,ImageDraw
R=Path.cwd();H=R/'build/video-cut/salazar-source-colors-20261204';T=R/'content/sprites/salazar-v2-source-colors-r09'
s=importlib.util.spec_from_file_location('align',R/'build/video-cut/salazar-new-20261203/source_color_mapping.py');align=importlib.util.module_from_spec(s);s.loader.exec_module(align)
read=lambda p:json.loads(Path(p).read_text(encoding='utf-8'));jobs={j['clip']['clip']:j for j in read(H/'input-snapshot.json')['jobs']};native=read(T/'cut-result.json')['clips'];report={};review=[]
for name,r in native.items():
 c=jobs[name]['clip'];start=r.get('loopFirst',r['first']);n=r['frames'];oldr=jobs[name]['result'];peak=(-1,0);opaque=0
 assert r['nat']==oldr['nat'] and r['frames']==oldr['frames'] and r['frameMs']==oldr['frameMs']
 for i in range(n):
  f=np.asarray(Image.open(R/r['pattern'].replace('{}',str(i+1))).convert('RGBA'));assert list(f.shape[1::-1])==r['nat'];x,y=r['sourceColors']['origins'][i];photo=align.crop(np.asarray(Image.open(R/c['src']/f'src-{start+i:04d}.png').convert('RGB')),x,y,*r['nat']);core=f[:,:,3]>=250;assert np.array_equal(f[:,:,:3][core],photo[core]),(name,i,'RGB does not match source');opaque+=int(core.sum())
  a=align.crop(np.asarray(Image.open(R/c['src']/f'alpha-{start+i:04d}.png').convert('L')),x,y,*r['nat']) if name=='move-left' else np.asarray(Image.open(R/oldr['pattern'].replace('{}',str(i+1))).convert('RGBA'))[:,:,3]
  assert np.array_equal(f[:,:,3],np.where(a<8,0,a).astype('uint8')),(name,i,'alpha changed')
  area=int(f[:,:,3].sum());peak=max(peak,(area,i))
 report[name]={'frames':n,'durationSeconds':n*r['frameMs']/1000,'opaqueSourcePixelsExact':opaque,'alphaReference':r['sourceColors']['alphaReference'],'peakFrame':peak[1]};review.append((name,peak[1]));print(name,'checked',n,'frames',flush=True)
 for tag,limit in [('-64-media',64),('-36-media',36),('-cine-media',None)]:
  v=read(T/f'cut-result{tag}.json')['clips'][name];assert v['frames']==(min(n,limit) if limit else n);assert abs(v['frames']*v['frameMs']-n*r['frameMs'])<1e-7
  for i in range(v['frames']):
   p=R/v['pattern'].replace('{}',str(i+1));assert p.exists();assert Image.open(p).size==tuple(v['nat'])
for tag in ['', '-64-media','-36-media','-cine-media']:
 d=read(T/f'cut{tag}.json');assert d['preserveSourceColor'];assert 'light' not in d
 for o in [d]+d['clips']:
  assert not any(k in o for k in ['colorMatch','exposure','flatHair','flatRegions','hairMatch']);assert not any(o.get(k) for k in ['flatLight','postReduceLight','postOutputLight'])
# Every clip: the source photo, original matte and exported sprite, over green.
for group in range((len(review)+3)//4):
 items=review[group*4:group*4+4];out=Image.new('RGB',(2160,760*len(items)),(25,25,25));draw=ImageDraw.Draw(out)
 for row,(name,i) in enumerate(items):
  r=native[name];c=jobs[name]['clip'];k=r.get('loopFirst',r['first'])+i;x,y=r['sourceColors']['origins'][i];w,h=r['nat'];photo=Image.fromarray(align.crop(np.asarray(Image.open(R/c['src']/f'src-{k:04d}.png').convert('RGB')),x,y,w,h));alpha=Image.fromarray(align.crop(np.asarray(Image.open(R/c['src']/f'alpha-{k:04d}.png').convert('L')),x,y,w,h));matte=photo.convert('RGBA');matte.putalpha(alpha);sprite=Image.open(R/r['pattern'].replace('{}',str(i+1))).convert('RGBA')
  for col,(im,label) in enumerate([(photo,'VIDEO'),(matte,'MATTE ORIGINAL'),(sprite,'SPRITE SEM CORRECAO')]):
   im.thumbnail((710,720),Image.Resampling.LANCZOS);bg=Image.new('RGBA',im.size,(0,255,0,255));bg.alpha_composite(im.convert('RGBA'));out.paste(bg.convert('RGB'),(col*720+(720-im.width)//2,row*760+30));draw.text((col*720+5,row*760+8),f'{name} {label} source {k}',fill='white')
 out.save(H/f'review-source-colors-{group+1}.png')
write=lambda p,d:Path(p).write_text(json.dumps(d,indent=1)+'\n',encoding='utf-8');write(H/'independent-validation.json',{'clips':report,'NativeFrames':sum(v['frames'] for v in report.values()),'allOpaqueSourcePixelsExact':True,'allFrameCountsAndDurationsPreserved':True,'allColorTreatmentsAbsentOrDisabled':True});print('VALIDATED ALL17',flush=True)
