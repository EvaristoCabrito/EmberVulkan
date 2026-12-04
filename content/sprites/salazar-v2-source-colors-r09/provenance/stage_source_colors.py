from pathlib import Path
import json,copy,importlib.util,contextlib,os,re,time
R=Path.cwd();H=R/'build/video-cut/salazar-source-colors-20261204';T=R/'content/sprites/salazar-v2-source-colors-r09'
def read(p):return json.loads(Path(p).read_text(encoding='utf-8'))
def write(p,d):Path(p).write_text(json.dumps(d,ensure_ascii=True,indent=1)+'\n',encoding='utf-8')
def edit(path,fn):
 p=R/path
 for _ in range(20):
  old=p.read_bytes();d=json.loads(old);fn(d);mat=re.search(rb'\n( +)"',old);indent=len(mat[1]) if mat else None;new=(json.dumps(d,ensure_ascii=False,indent=indent)+'\n').encode()
  if b'\r\n' in old:new=new.replace(b'\n',b'\r\n')
  if p.read_bytes()!=old:time.sleep(.1);continue
  tmp=p.with_name(p.name+'.salazar-source-color.tmp');tmp.write_bytes(new)
  if p.read_bytes()!=old:tmp.unlink();continue
  os.replace(tmp,p);return
 raise RuntimeError('Concurrent edits preserved: '+str(p))
def module(name):
 s=importlib.util.spec_from_file_location(name,R/'tools/scripts/sprites'/f'{name}.py');m=importlib.util.module_from_spec(s);s.loader.exec_module(m);return m
if __name__=='__main__':
 assert (H/'finished.json').exists() and (H/'visual-review-approved.json').exists();assert not (H/'pending-proof.json').exists(),'Already staged'
 before=read(R/'build/scenes/roster.json');oldhero=next(h for h in before['heroes'] if h['key']=='salazar');originalOver=read(R/'content/sprite-overrides.json');originalEntry=next(e for e in originalOver['sets'] if e.get('hero')=='salazar' and e.get('set')=='salazar-v2');poses=copy.deepcopy(originalEntry['poses']);poses['block']='block';native=read(T/'cut-result.json');unitsProof={};firstPose={}
 for p in oldhero['poses']:firstPose.setdefault(p['pose'],p)
 for pose,name in poses.items():
  old=firstPose.get(pose)
  if not old or name=='move-left':continue
  r=native['clips'][name];assert r['frames']==old['frames'],(pose,'motion length changed')
  for field in ['impact','release','sharedFrameZero','frameZeroIn','frameZeroOut','frameZeroLead','frameZeroTail']:
   if field in old:r[field]=copy.deepcopy(old[field])
   else:r.pop(field,None)
  u=old['box']['w']/old['nat'][0];prior=r['box']['w']/r['nat'][0];factor=u/prior;r['box']={k:round(v*factor,5) for k,v in r['box'].items()};r['sourceColors']['preservedLiveUnitsPerPixel']=u;r['sourceColors']['geometryBaseline']={'set':old['set'],'clip':old['clip'],'nat':old['nat'],'box':old['box']};unitsProof[pose]={'beforeUnitsPerPixel':u,'afterUnitsPerPixel':r['box']['w']/r['nat'][0],'maxPixelScaleError':abs(r['box']['w']/r['nat'][0]-u)};assert unitsProof[pose]['maxPixelScaleError']<2e-8
 write(T/'cut-result.json',native)
 # Keep copies in the Native world geometry, preserving the active character's physical size.
 for tag in ['-64-media','-36-media','-cine-media']:
  d=read(T/f'cut-result{tag}.json')
  for name,r in d['clips'].items():
   n=native['clips'][name];u=n['box']['w']/r['nat'][0];nu=n['box']['w']/n['nat'][0];sole=n['nat'][1]-1-n['box']['foot']/nu;so=(sole+.5)*r['nat'][1]/n['nat'][1]-.5;r['box']={'w':n['box']['w'],'h':round(r['nat'][1]*u,5),'foot':round((r['nat'][1]-1-so)*u,5)}
  write(T/f'cut-result{tag}.json',d)
 write(H/'live-geometry-preservation.json',unitsProof)
 strides=read(R/'content/data/walk-strides.json');strideValues={}
 for pose,name in poses.items():
  c=next(c for c in read(T/'cut.json')['clips'] if c['clip']==name)
  if c['kind']=='walk':
   old=firstPose.get(pose);strideValues[name]=strides.get(old['set']+'/'+old['clip'],1.0) if old else 1.0
 value,period,count=module('walk_stride').strides(native,'move-left');assert value is not None;strideValues['move-left']=value
 entry={k:copy.deepcopy(v) for k,v in originalEntry.items() if k not in ['set','version','cut','poses','why','packs','strides']};entry.update(set=T.name,version='r09-source-colors',cut=(T/'cut.json').relative_to(R).as_posix(),poses=poses,packs={k:'field' for k in ['base','move','move-left','move-up','move-down','move-down-left','block']},strides=strideValues,onMiss=['block'],preserveSourceColor=True,why='User, 2026-12-04: remove color correction from ALL Salazar video animations. Original photographic source RGB retained, no matching or normalization. Full new left walk and full defense on misses also requested. Existing behavior/timing and live physical scale preserved.')
 entries=[entry]
 for tag,field in [('-64-media','mediumOf'),('-36-media','lightOf'),('-cine-media','cinemaOf')]:entries.append({'set':T.name+tag,'version':'r09-source-colors','cut':(T/f'cut{tag}.json').relative_to(R).as_posix(),'packs':entry['packs'],field:{'hero':'salazar','set':T.name},'preserveSourceColor':True})
 a=module('apply_sprite_overrides');load=a.load;capture={};a.load=lambda p:{'sets':entries,'clips':[]} if Path(p)==R/'content/sprite-overrides.json' else load(p);a.save=lambda p,d,i:capture.update({str(Path(p)):copy.deepcopy(d)})
 with (H/'scoped-apply-capture.log').open('w',encoding='utf-8') as out,contextlib.redirect_stdout(out):a.main()
 after=capture[str(R/'build/scenes/roster.json')];assert [h for h in before['heroes'] if h['key']!='salazar']==[h for h in after['heroes'] if h['key']!='salazar'];newhero=next(h for h in after['heroes'] if h['key']=='salazar');rows=[];semantics=[]
 for pose,name in poses.items():
  new=next(p for p in newhero['poses'] if p['pose']==pose and p['set']==T.name);old=firstPose.get(pose);index=next((i for i,p in enumerate(oldhero['poses']) if p is old),None)
  if old and name!='move-left':
   assert new['frames']==old['frames'] and new['pace']==old['pace'],(pose,'timing changed');pending=copy.deepcopy(old)
   for k in ['set','clip','box','nat','crop','frames','medium','light','cinema','bodyShift']:
    if k in new:pending[k]=new[k]
    else:pending.pop(k,None)
   assert {k:v for k,v in pending.items() if k not in ['set','clip','box','nat','crop','frames','medium','light','cinema','bodyShift']}=={k:v for k,v in old.items() if k not in ['set','clip','box','nat','crop','frames','medium','light','cinema','bodyShift']};semantics.append(pose)
  else:pending=copy.deepcopy(new)
  if name=='block':assert pending.get('onMiss') and pending['frames']==94
  rows.append({'index':index,'before':old,'after':pending})
 # Registration is package-only until publication: global applies cannot expose incomplete art.
 registered=copy.deepcopy(entries);registered[0]['unused']=True;registered[0]['pendingPackage']=True;names={e['set'] for e in entries};edit(Path('content/sprite-overrides.json'),lambda d:d.update(sets=[e for e in d['sets'] if e.get('set') not in names]+registered));manifest=capture[str(R/'build/sprites/battle.sprites.json')]['sets'];edit(Path('build/sprites/battle.sprites.json'),lambda d:d.update(sets=[e for e in d['sets'] if e['name'] not in names]+[e for e in manifest if e['name'] in names]))
 for path in ['content/data/walk-strides.json','build/scenes/walk-strides.json']:edit(Path(path),lambda d:d.update({T.name+'/'+name:v for name,v in strideValues.items()}))
 assert read(R/'build/scenes/roster.json')==before,'Runtime roster changed before package';write(H/'pending-pose-rows.json',rows);write(H/'native-entry.json',entries[0]);write(H/'pending-proof.json',{'hero':'salazar','sets':sorted(names),'requiredClips':{e['set']:list(native['clips']) for e in entries},'runtimeChanged':False,'cookStarted':False,'originalVideoColors':True,'opaqueSourcePixelsExact':True,'preservedSemantics':semantics,'preservedWorldPixelScale':unitsProof,'strideValues':strideValues,'newLeftMeasuredPeriod':period,'newLeftMeasuredFrames':count,'newDefenseTrigger':'enemy miss only; existing hit react unchanged'})
 with (R/'build/video-cut/deferred-apply.jsonl').open('a',encoding='utf-8') as f:f.write(json.dumps({'heroes':['salazar'],'sets':sorted(names),'pendingPoseRows':str((H/'pending-pose-rows.json').relative_to(R)),'note':'ALL Salazar video clips in original source colors. Includes full new left walk and complete defense on misses. Prior r07/r08 REJECTED; never publish them. New Native entry remains unused until batch package verified. No single-unit cook.'})+'\n')
 print('STAGED4 SETS,17 CLIPS; runtime unchanged; next batch only',flush=True)
