"""Scoped standard apply for the two approved Kael poses. Never cooks."""
import copy,hashlib,importlib.util,json,os,time
from pathlib import Path

ROOT=Path(r'C:\EmberEngineB'); HERE=Path(__file__).resolve().parent
SET='kael-v3-potion-buff-natural-r07'; FOLDER=ROOT/'content/sprites'/SET
NAMES=[SET,SET+'-64-media',SET+'-36-media',SET+'-cine-media']
def read(path):return json.loads(Path(path).read_text(encoding='utf-8'))
def atomic(path,transform):
    path=Path(path)
    for _ in range(30):
        old=path.read_bytes();data=json.loads(old);transform(data)
        new=(json.dumps(data,ensure_ascii=False,indent=None if path.name=='roster.json' else 1)+'\n').encode()
        temp=path.with_name(path.name+'.kael-approved.tmp')
        if path.read_bytes()!=old:time.sleep(.1);continue
        temp.write_bytes(new)
        if path.read_bytes()!=old:temp.unlink();continue
        os.replace(temp,path);return
    raise RuntimeError('Concurrent edits preserved: '+str(path))

def entries(roster):
    hero=next(h for h in roster['heroes'] if h['key']=='kael')
    idle=next(p for p in hero['poses'] if p['pose']=='idle')
    assert idle['set']=='kael-v3' and idle['clip']=='base' and idle['zeroFrame']==128
    assert len(set(idle['bodyShift']))==1 and idle.get('fromZero')
    old=read(ROOT/'content/sprites/kael-v3/cut-result.json')['clips']['base']
    cut=read(FOLDER/'cut-result.json')['clips']
    world_shift=-idle['bodyShift'][0]*idle['box']['w']
    shifts={name:[world_shift+old['bodyAt']-p['bodyAt']]*2 for name,p in cut.items()}
    native=dict(set=SET,version='natural-r07',hero='kael',cut=f'content/sprites/{SET}/cut.json',
                poses={'potion':'potion','nonDamageSkill':'nonDamageSkill'},
                labels={'potion':'Usar item','nonDamageSkill':'Buff / debuff'},
                packs={'potion':'field','nonDamageSkill':'field'},center=False,headShift=shifts,
                idleReturn={'potion':128,'nonDamageSkill':128},sharedZeroIdle=True,
                approvedReference='gold-core-test-r07/dark-25.png',sourceColors=True,
                why='User approved natural r07: item use and golden buffs/debuffs. Both videos complete 0-93, no light/color curve.')
    out=[native]
    for suffix,filename,field in [('64-media','cut-64-media.json','mediumOf'),
                                  ('36-media','cut-36-media.json','lightOf'),
                                  ('cine-media','cut-cine-media.json','cinemaOf')]:
        out.append(dict(set=SET+'-'+suffix,version=read(FOLDER/filename)['version'],
                        cut=f'content/sprites/{SET}/{filename}',packs=native['packs'],
                        preserveOtherSets=True,**{field:{'hero':'kael','set':SET}}))
    return out

def generate(items):
    sp=importlib.util.spec_from_file_location('kael_scoped_apply',ROOT/'tools/scripts/sprites/apply_sprite_overrides.py')
    mod=importlib.util.module_from_spec(sp);sp.loader.exec_module(mod)
    original=mod.load;captured={}
    def load(path):
        if Path(path).resolve()==(ROOT/'content/sprite-overrides.json').resolve():
            return {'sets':copy.deepcopy(items),'clips':[]}
        return original(path)
    def save(path,data,indent):captured[Path(path).resolve()]=copy.deepcopy(data)
    mod.load=load;mod.save=save;mod.main()
    return captured

def main():
    assert read(HERE/'approved-status.json')['stage']=='approved_cuts_complete_not_applied'
    approval=read(HERE/'review-decision.json')
    assert approval['decision'] in ['approved_reference','approved_full_sequence']
    assert approval['approvedReference']=='gold-core-test-r07/dark-25.png'
    roster=read(ROOT/'build/scenes/roster.json');items=entries(roster);generated=generate(items)
    after=generated[(ROOT/'build/scenes/roster.json').resolve()]
    before_heroes={h['key']:h for h in roster['heroes']};after_heroes={h['key']:h for h in after['heroes']}
    assert before_heroes.keys()==after_heroes.keys()
    assert all(before_heroes[k]==after_heroes[k] for k in before_heroes if k!='kael')
    old=before_heroes['kael'];new=after_heroes['kael'];rows=[]
    for p in old['poses']:
        q=next(x for x in new['poses'] if x['pose']==p['pose'])
        if p['pose']=='idle':
            expected=copy.deepcopy(p);expected.update(sharedFrameZero=True,frameZeroIn=True,frameZeroOut=True)
            assert q==expected
            rows.append(dict(pose='idle',before=p,after=q))
        else:assert p==q
    for pose in ['potion','nonDamageSkill']:
        p=next(x for x in new['poses'] if x['pose']==pose)
        assert p['frames']==94 and len(p['pace'])==940 and p['set']==SET
        assert p['medium']==NAMES[1] and p['light']==NAMES[2] and p['cinema']==NAMES[3]
        assert p['frameZeroIn'] and p['frameZeroOut']
        rows.append(dict(pose=pose,before=next((x for x in old['poses'] if x['pose']==pose),None),after=p))
    pending=copy.deepcopy(items)
    for item in pending:item.update(unused=True,pendingPackage=True)
    def registry(d):
        for item in pending:
            existing=next((s for s in d['sets'] if s.get('set')==item['set']),None)
            if existing is None:d['sets'].append(item)
            else:
                a={k:v for k,v in existing.items() if k not in ['unused','pendingPackage']}
                b={k:v for k,v in item.items() if k not in ['unused','pendingPackage']}
                assert a==b,'Preserve a newer entry: '+item['set']
    atomic(ROOT/'content/sprite-overrides.json',registry)
    newsets=[s for s in generated[(ROOT/'build/sprites/battle.sprites.json').resolve()]['sets'] if s['name'] in NAMES]
    assert len(newsets)==4
    def manifest(d):d['sets']=[s for s in d['sets'] if s['name'] not in NAMES]+newsets
    atomic(ROOT/'build/sprites/battle.sprites.json',manifest)
    required={name:{'potion':n,'nonDamageSkill':n} for name,n in zip(NAMES,[94,64,36,94])}
    (HERE/'pending-pose-rows.json').write_text(json.dumps(rows,indent=1),encoding='utf-8')
    proof=dict(stage='registered_for_next_batch',otherHeroesUnchanged=True,oldKaelPosesUnchanged=True,
               idleArtworkTimingScaleAlignmentUnchanged=True,idleConnectionFlagsOnly=True,
               runtimeActivated=False,cookedByThisTask=False,requiredClips=required,
               sourceFrames=[0,93],sourceColors=True,sourceVideoSeconds=94/24)
    (HERE/'pending-package-proof.json').write_text(json.dumps(proof,indent=2))
    print(json.dumps(proof),flush=True)

if __name__=='__main__':main()
