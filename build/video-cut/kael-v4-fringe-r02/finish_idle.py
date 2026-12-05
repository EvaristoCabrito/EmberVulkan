"""Complete the requested V4 idle after its CPU matte. Never cooks or changes V1."""
import copy,importlib.util,json,os,subprocess,sys,time
from pathlib import Path
import numpy as np
from PIL import Image,ImageOps,ImageDraw
ROOT=Path(r'C:\EmberEngineB');HERE=Path(__file__).resolve().parent;FOLDER=ROOT/'content/sprites/kael-v4-fringe-r02'
sys.path.insert(0,str(ROOT/'build/video-cut/kael-potion-buff-20261204'))
from register_approved import atomic,read
NAMES=['kael-v4-fringe-r02','kael-v4-fringe-r02-64-media','kael-v4-fringe-r02-36-media','kael-v4-fringe-r02-cine-media']
def write(p,d):Path(p).write_text(json.dumps(d,ensure_ascii=False,indent=1)+'\n',encoding='utf-8')
def status(stage,**kw):write(HERE/'idle-status.json',dict(stage=stage,cookedByThisTask=False,**kw));print(stage,kw,flush=True)
def run(*args):subprocess.run([sys.executable,'-u','-I',*map(str,args)],cwd=ROOT,check=True)
def entries():
    native=dict(set='kael-v4-fringe-r02',version='r02',cut='content/sprites/kael-v4-fringe-r02/cut.json',hero='kael',
                poses={'idle':'base'},packs={'base':'field'},idleFromZero=True,centerIdle=True,
                sourceColors=True,why='V4 main slot: replace only idle with the entire KaelFrameZeroIdle. All other V1 moves inherited unchanged.')
    rows=[native]
    for suffix,field in [('64-media','mediumOf'),('36-media','lightOf'),('cine-media','cinemaOf')]:
        rows.append(dict(set='kael-v4-fringe-r02-'+suffix,version=read(FOLDER/('cut-'+suffix+'.json'))['version'],
                         cut='content/sprites/kael-v4-fringe-r02/cut-'+suffix+'.json',packs={'base':'field'},
                         preserveOtherSets=True,**{field:{'hero':'kael','set':'kael-v4-fringe-r02'}}))
    return rows
def generate(items):
    sp=importlib.util.spec_from_file_location('kael_v4_apply',ROOT/'tools/scripts/sprites/apply_sprite_overrides.py')
    mod=importlib.util.module_from_spec(sp);sp.loader.exec_module(mod);original=mod.load;captured={}
    def load(path):
        if Path(path).resolve()==(ROOT/'content/sprite-overrides.json').resolve():return {'sets':copy.deepcopy(items),'clips':[]}
        return original(path)
    mod.load=load;mod.save=lambda p,d,i:captured.update({Path(p).resolve():copy.deepcopy(d)})
    mod.main();return captured
def review():
    result=read(FOLDER/'cut-result.json')['clips']['base'];pattern=result['pattern']
    frames=[0,25,50,75,100,125,142];out=Image.new('RGB',(1260,len(frames)*540),(35,35,35));draw=ImageDraw.Draw(out)
    for row,i in enumerate(frames):
        src=Image.open(ROOT/'build/video-cut/kael-v4-20261204/idle'/f'src-{i:04d}.png').convert('RGBA');alpha=Image.open(ROOT/'build/video-cut/kael-v4-20261204/idle'/f'alpha-{i:04d}.png').convert('L')
        bb=alpha.point(lambda v:255 if v>8 else 0).getbbox();assert bb
        box=(max(0,bb[0]-20),max(0,bb[1]-20),min(src.width,bb[2]+20),min(src.height,bb[3]+20))
        matte=src.copy();matte.putalpha(alpha)
        sprite=Image.open(ROOT/ pattern.replace('{}',str(i+1))).convert('RGBA')
        for col,(label,im) in enumerate([('VIDEO',src.crop(box)),('MATTE',matte.crop(box)),('SPRITE',sprite)]):
            tile=Image.new('RGBA',(420,510),(0,240,0,255));thumb=ImageOps.contain(im,(410,500));tile.alpha_composite(thumb,((420-thumb.width)//2,(510-thumb.height)//2))
            out.paste(tile.convert('RGB'),(col*420,row*540+28));draw.text((col*420+6,row*540+6),f'{label} / {i}',fill='white')
    out.save(HERE/'video-matte-sprite-review.jpg',quality=94)
    a=np.asarray(Image.open(ROOT/'build/video-cut/kael-v4-20261204/idle/alpha-0000.png'))
    edge=[]
    for i in range(143):
        alpha=np.asarray(Image.open(ROOT/'build/video-cut/kael-v4-20261204/idle'/f'alpha-{i:04d}.png'))
        if max(alpha[0].max(),alpha[-1].max(),alpha[:,0].max(),alpha[:,-1].max())>128:edge.append(i)
    checks={}
    for name,file,count in [('Alta','cut-result.json',143),('Media','cut-result-64-media.json',64),('Leve','cut-result-36-media.json',36),('Cinematica','cut-result-cine-media.json',143)]:
        r=read(FOLDER/file)['clips']['base'];assert r['frames']==count
        for i in range(1,count+1):
            with Image.open(ROOT/r['pattern'].replace('{}',str(i))) as im:
                assert im.mode=='RGBA' and im.getchannel('A').getbbox()
        checks[name]=dict(frames=count,sourceSeconds=round(r['frameMs']*count/1000,6),native=r['nat'])
    write(HERE/'quality-proof.json',dict(qualities=checks,sourceFrames=[0,142],excludedFrames=[],videoBorderContact=edge,colorCorrection=False))
    assert not edge,'The source figure reaches its frame border: inspect before applying'
def register():
    items=entries();captured=generate(items)
    before=read(ROOT/'build/scenes/roster.json');after=captured[(ROOT/'build/scenes/roster.json').resolve()]
    b={h['key']:h for h in before['heroes']};a={h['key']:h for h in after['heroes']};assert a.keys()==b.keys()
    assert all(a[k]==b[k] for k in b if k!='kael')
    frozen=read(ROOT/'content/data/kael-v1-frozen-20261204.json')['hero']
    assert b['kaelV1']['poses']==frozen['poses']
    for pose in b['kael']['poses']:
        if pose['pose']!='idle':assert pose==next(x for x in a['kael']['poses'] if x['pose']==pose['pose'])
    idle=next(p for p in a['kael']['poses'] if p['pose']=='idle');assert idle['set']=='kael-v4-fringe-r02' and idle['frames']==143
    assert idle.get('zeroFrame',0)==0 and idle.get('fromZero')
    write(HERE/'pending-idle.json',dict(before=next(p for p in b['kael']['poses'] if p['pose']=='idle'),after=idle))
    def registry(d):
        for row in items:
            entry=copy.deepcopy(row);entry.update(unused=True,pendingPackage=True)
            old=next((s for s in d['sets'] if s.get('set')==row['set']),None)
            if old is None:d['sets'].append(entry)
            else:assert old==entry,'Preserve newer V4 entry'
    atomic(ROOT/'content/sprite-overrides.json',registry)
    additions=[s for s in captured[(ROOT/'build/sprites/battle.sprites.json').resolve()]['sets'] if s['name'] in NAMES]
    assert len(additions)==4
    atomic(ROOT/'build/sprites/battle.sprites.json',lambda d:d.update(sets=[s for s in d['sets'] if s['name'] not in NAMES]+additions))
    line=dict(heroes=['kael','kaelV1'],sets=NAMES,unchanged=[],reason='Kael V4 idle r02: hair and shoulder fringe correction only')
    deferred=ROOT/'build/video-cut/deferred-apply.jsonl'
    existing=deferred.read_text(encoding='utf-8') if deferred.exists() else ''
    if not any(json.loads(s).get('reason')==line['reason'] for s in existing.splitlines() if s.strip()):
        with deferred.open('a',encoding='utf-8') as f:f.write(json.dumps(line)+'\n')
    write(HERE/'pending-package-proof.json',dict(requiredClips={s:{'base':n} for s,n in zip(NAMES,[143,64,36,143])},
         onlyReplacement='idle',frozenV1Unchanged=True,allOtherV4PosesInheritedUnchanged=True,runtimeActivated=False,cookedByThisTask=False))
def main():
    while True:
        n=sum((ROOT/'build/video-cut/kael-v4-20261204/idle'/f'alpha-{i:04d}.png').exists() and (ROOT/'build/video-cut/kael-v4-20261204/idle'/f'src-{i:04d}.png').exists() for i in range(143))
        if n==143:break
        status('waiting_for_cpu_matte',completed=n,total=143);time.sleep(30)
    # Freeze geometry at the first frame, never normalize the new source's colors.
    alpha=np.asarray(Image.open(ROOT/'build/video-cut/kael-v4-20261204/idle/alpha-0000.png'));ys,xs=np.nonzero(alpha>128)
    top=int(ys.min());floor=int(ys.max());height=floor-top+1
    for name in ['cut.json','cut-64-media.json','cut-36-media.json']:
        spec=read(FOLDER/name);spec['clips'][0].update(figurePx=height,floorRow=floor,bodyAt=-0.1897,bodyAtFrame=0)
        write(FOLDER/name,spec)
    status('cutting_four_qualities',sourceFrames=143,sourceColors=True)
    for name in ['cut.json','cut-64-media.json','cut-36-media.json']:run(ROOT/'tools/scripts/sprites/video_sprite.py',FOLDER/name)
    review();register();status('cut_and_registered_waiting_visual_review_and_batch',completed=143,total=143,qualities=4)
if __name__=='__main__':
    try:main()
    except Exception as e:status('review_required',error=str(e));raise
