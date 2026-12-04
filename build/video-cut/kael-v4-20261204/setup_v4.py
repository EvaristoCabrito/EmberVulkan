"""Kael V4 starts from the complete frozen V1. No cook, no changes to old art."""
import copy,json,os,re
from pathlib import Path
ROOT=Path(r'C:\EmberEngineB'); HERE=Path(__file__).resolve().parent
def read(p): return json.loads(Path(p).read_text(encoding='utf-8'))
def put(p,d,indent=1):
    p=Path(p);p.parent.mkdir(parents=True,exist_ok=True)
    q=p.with_name(p.name+'.kael-v4.tmp');q.write_text(json.dumps(d,ensure_ascii=False,indent=indent)+'\n',encoding='utf-8');os.replace(q,p)
def json_change(data,kind):
    d=json.loads(data)
    if kind=='classes':
        if not any(h['name']=='Kael V1' for h in d['heroes']):d['heroes'].append(dict(name='Kael V1',classId='vanguard'))
        if 'Kael' in d.get('heroBaseClasses',{}):d['heroBaseClasses']['Kael V1']=copy.deepcopy(d['heroBaseClasses']['Kael'])
    elif kind=='portraits':d['heroes']['Kael V1']=copy.deepcopy(d['heroes']['Kael'])
    elif kind=='size':
        d['sizes']['kaelV1']=d['sizes']['kael']
        d.setdefault('why',{})['kaelV1']='Frozen V1 retains the current Kael size, unchanged.'
    elif kind=='quality':
        if 'kaelV1' not in d['cast']:d['cast'].append('kaelV1')
    elif kind=='rules':d['heroSprites']['Kael V1']='kaelFinal'
    elif kind=='world':
        for key in ['baseClass','joinIndex','portraits']:
            d['tables'][key]['Kael V1']=copy.deepcopy(d['tables'][key]['Kael'])
    elif kind=='catalog':
        h=copy.deepcopy(d['heroes']['Kael']);h.update(key='kaelV1',sprite='kaelFinal',classId='vanguard')
        idle=next(p for p in read(ROOT/'content/data/kael-v1-frozen-20261204.json')['poses'] if p['pose']=='idle')
        for key in ['set','clip','box','nat','crop','frames','pace']:
            if key in idle:h[key]=copy.deepcopy(idle[key])
        d['heroes']['Kael V1']=h
    elif kind=='overrides':
        ru=dict(heroes=['kaelV1'],poses='content/data/kael-v1-frozen-20261204.json',
                newHero=dict(name='Kael V1',group='hero',sprite='kaelFinal',reversed=True,classId='vanguard'),
                why='User: freeze current Kael as V1; V4 uses the main Kael slot and inherits every other V1 movement.')
        existing=next((x for x in d.get('reuse',[]) if 'kaelV1' in x.get('heroes',[])),None)
        if existing is None:d.setdefault('reuse',[]).append(ru)
        else:existing.update(ru)
        v4=dict(heroes=['kael'],poses='content/data/kael-v4-poses.json',
                newHero=dict(name='Kael',group='hero',sprite='kaelFinal',reversed=True,classId='vanguard'),
                why='V4 main slot starts from all frozen V1 moves. Its canonical pose file changes only the poses the user requests, as Isolde V3.')
        existing=next((x for x in d.get('reuse',[]) if x.get('heroes')==['kael']),None)
        if existing is None:d.setdefault('reuse',[]).append(v4)
        else:existing.update(v4)
    return (json.dumps(d,ensure_ascii=False,indent=None if kind in ['world','catalog'] else 2 if kind=='rules' else 1)+'\n').encode()
JSON_FILES={'content/ember-classes.json':'classes','content/hero-portraits.json':'portraits',
            'content/data/battle-rules.json':'rules','content/data/overworld.json':'world',
            'content/data/editor-catalog.json':'catalog','content/sprite-overrides.json':'overrides',
            'content/unit-size.json':'size','content/sprite-quality.json':'quality'}
def code_change(data,kind):
    s=data.decode('utf-8')
    if kind=='party' and '"Kael V1"' not in s:
        match=re.search(r'kPartyHeroes\[(\d+)\](\s*=\s*\{)([^}]+)\}',s)
        assert match
        replacement='kPartyHeroes['+str(int(match[1])+1)+']'+match[2]+match[3].rstrip()+', "Kael V1"}'
        s=s[:match.start()]+replacement+s[match.end():]
        assert '"Kael V1"' in s
    elif kind=='reserve' and '"Kael V1"' not in s:
        s=s.replace('"Isolde V1", "VossFinal"};','"Isolde V1", "VossFinal", "Kael V1"};')
        assert '"Kael V1"' in s
    elif kind=='class' and 'hero == "Kael V1"' not in s:
        s=s.replace('static const char* ownHeroClass(const std::string& hero) {',
                    'static const char* ownHeroClass(const std::string& hero) {\n    if (hero == "Kael V1") return "vanguard";')
        assert 'hero == "Kael V1"' in s
    return s.encode('utf-8')
CODE_FILES={'engine/world/Overworld.h':'party','apps/sandbox/CampaignUi.h':'reserve','apps/sandbox/OverworldStage.h':'class'}
def main():
    frozen=read(ROOT/'content/data/kael-v1-frozen-20261204.json')
    current=ROOT/'content/data/kael-v4-poses.json'
    if not current.exists():put(current,dict(about='Kael V4: all V1 moves inherited; only explicitly requested poses are replaced here.',poses=copy.deepcopy(frozen['poses'])))
    roster=read(ROOT/'build/scenes/roster.json');original=next(h for h in roster['heroes'] if h['key']=='kael')
    assert original==frozen['hero'],'Preserve a newer Kael; review baseline first'
    old=copy.deepcopy(frozen['hero']);old.update(key='kaelV1',name='Kael V1')
    existing=next((h for h in roster['heroes'] if h['key']=='kaelV1'),None)
    if existing is None:roster['heroes'].append(old)
    else:assert existing==old
    put(ROOT/'build/scenes/roster.json',roster,None)
    for file,kind in JSON_FILES.items():
        p=ROOT/file;p.write_bytes(json_change(p.read_bytes(),kind))
    for file,kind in CODE_FILES.items():
        p=ROOT/file;p.write_bytes(code_change(p.read_bytes(),kind))
    folder=ROOT/'content/sprites/kael-v4'
    spec=dict(about='Kael V4 main slot. Complete new FrameZeroIdle; all other actions inherited unchanged from the frozen V1.',
              set='kael-v4',version='r01',figureUnits=2.58,preserveSourceColor=True,edgeKey=True,
              clips=[dict(clip='base',pose='idle',kind='stand',mode='pingpong',first=0,last=142,
                          video=r'C:\Users\evari\Desktop\Characters\Kael\V4\KaelFrameZeroIdle.mp4',
                          src='build/video-cut/kael-v4-20261204/idle',bodyAt=-0.1897,bodyAtFrame=0,
                          sharedFrameZero=True,frameZeroIn=True,frameZeroOut=True,frameZeroLead=1,frameZeroTail=1)])
    for filename,suffix,count in [('cut.json','',None),('cut-64-media.json','64-media',64),('cut-36-media.json','36-media',36)]:
        d=copy.deepcopy(spec)
        if suffix:
            d.update(set='kael-v4-'+suffix,version='media'+str(count)+'-r01',frameCount=count,result='cut-result-'+suffix+'.json')
            d['clips'][0]['scaleTo']=610
        p=folder/filename
        if not p.exists():put(p,d)
    put(HERE/'version-plan.json',dict(mainHero='kael',mainVersion='V4',preservedHero='kaelV1',preservedName='Kael V1',
        frozenPoseCount=len(old['poses']),inheritedV4Poses=[p['pose'] for p in old['poses'] if p['pose']!='idle'],
        onlyReplacement='idle',sourceFrames=[0,142],sourceColors=True,cookedByThisTask=False))
    print('V1 frozen with every pose; V4 setup and complete idle specs prepared.',flush=True)
if __name__=='__main__':main()
