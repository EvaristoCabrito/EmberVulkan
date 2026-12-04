"""Publish only the reviewed V4 idle after the shared package contains every quality. Never cooks."""
import copy,ctypes,json,mmap,os,struct,sys,time
from pathlib import Path
ROOT=Path(r'C:\EmberEngineB');HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT/'build/video-cut/kael-potion-buff-20261204'))
from register_approved import atomic,read
import publish_after_batch as pak_reader
sys.path.insert(0,str(HERE))
from finish_idle import entries,NAMES
def connect_approved_new_actions(poses):
    for p in poses:
        if p.get('set')=='kael-v3-potion-buff-natural-r07' and p['pose'] in ['potion','nonDamageSkill']:
            p['idleReturn']=0
def reconnect_registry(d):
    gold=next((s for s in d['sets'] if s.get('set')=='kael-v3-potion-buff-natural-r07'),None)
    if gold is not None:gold['idleReturn']={'potion':0,'nonDamageSkill':0}
def status(stage,**kw):
    (HERE/'publication-status.json').write_text(json.dumps(dict(stage=stage,cookedByThisTask=False,**kw),indent=2),encoding='utf-8')
def package_proof(required,pak_path=None):
    PAK=Path(pak_path) if pak_path is not None else ROOT/'build/sprites/battle.pak'
    with pak_reader.exclusive_reader(PAK) as f:
        original=os.fstat(f.fileno());size=original.st_size;h=struct.unpack('<8sII7Q',f.read(72))
        assert h[0]==b'EMBERPAK' and h[1]==1 and h[3]+h[2]*48<=size
        f.seek(h[4]);names=f.read(h[5]);f.seek(h[3]);table=f.read(h[2]*48);es={}
        for i in range(h[2]):
            e=struct.unpack_from('<4Q4I',table,i*48);es[names[e[4]:e[4]+e[5]].decode()]=e
        def data(name,limit):
            e=es[name];assert e[1]+e[2]<=size and e[3]<=limit
            f.seek(e[1]);raw=f.read(e[2])
            if e[6]==0:return raw
            assert e[6]==1
            dst=ctypes.create_string_buffer(e[3]);src=ctypes.create_string_buffer(raw)
            n=pak_reader._zstd.ZSTD_decompress(dst,e[3],src,len(raw))
            assert not pak_reader._zstd.ZSTD_isError(n) and n==e[3]
            return dst.raw
        roster=data('sprites/roster',10_000_000)
        magic,version,count,_=struct.unpack_from('<4I',roster)
        assert magic==0x52545352 and version==1 and len(roster)==16+8*count
        clip_ids=set(struct.unpack_from('<'+str(count)+'Q',roster,16))
        for s,clips in required.items():
            for c,count in clips.items():
                name=f'sprites/{s}/{c}';raw=data(name+'.clip',192);assert len(raw)==192
                v=struct.unpack_from('<14IfI',raw);assert v[0]==0x50494C43 and v[2]==count
                assert abs(v[2]/v[14]-143/24)<.001
                full_id,tail_id,full_bytes,tail_bytes=struct.unpack_from('<4Q',raw,64)
                assert full_id==es[name+'.full'][0] and tail_id==es[name+'.tail'][0]
                assert full_bytes==es[name+'.full'][3] and tail_bytes==es[name+'.tail'][3]
                assert es[name+'.clip'][0] in clip_ids
        # The old hero's complete set and its qualities must remain in the same package.
        for p in read(ROOT/'content/data/kael-v1-frozen-20261204.json')['poses']:
            for s in [p['set']]+[p[k] for k in ['medium','light','cinema'] if k in p]:
                assert f'sprites/{s}/{p["clip"]}.clip' in es
        current=PAK.stat()
        assert (current.st_size,current.st_mtime_ns,current.st_ino)==(original.st_size,original.st_mtime_ns,original.st_ino)
        return dict(bytes=size,mtimeNs=original.st_mtime_ns,allV1ClipsPreserved=True,allV4IdleQualitiesPresent=True,
                    path=str(PAK),launcherSwapPending=PAK.name=='battle-new.pak')
def commit_activation():
    from scoped_commit import commit
    def registry(data):
        d=json.loads(data)
        for row in entries():
            row=copy.deepcopy(row)
            old=next((s for s in d['sets'] if s.get('set')==row['set']),None)
            if old is None:d['sets'].append(row)
            else:old.clear();old.update(row)
        reconnect_registry(d)
        return (json.dumps(d,ensure_ascii=False,indent=1)+'\n').encode()
    def canonical(data):
        d=json.loads(data);pending=read(HERE/'pending-idle.json')
        idle=next(p for p in d['poses'] if p['pose']=='idle')
        flagged=copy.deepcopy(pending['before']);flagged.update(sharedFrameZero=True,frameZeroIn=True,frameZeroOut=True)
        assert idle in [pending['before'],pending['after'],flagged]
        idle.clear();idle.update(pending['after'])
        connect_approved_new_actions(d['poses'])
        return (json.dumps(d,ensure_ascii=False,indent=1)+'\n').encode()
    return commit('Activate reviewed Kael V4 idle after batch package verification',
                  {'content/sprite-overrides.json':registry,'content/data/kael-v4-poses.json':canonical})
def main():
    inspected={}
    while True:
        if not (HERE/'visual-review.json').exists():
            status('waiting_for_complete_visual_review');time.sleep(30);continue
        if not (HERE/'assets-commit.json').exists():
            status('waiting_for_verified_assets_commit');time.sleep(30);continue
        review=read(HERE/'visual-review.json');assert review.get('passed') is True
        required=read(HERE/'pending-package-proof.json')['requiredClips']
        proof=None
        for candidate in [ROOT/'build/sprites/battle.pak',ROOT/'build/sprites/battle-new.pak']:
            try:
                st=candidate.stat();stamp=(st.st_size,st.st_mtime_ns)
                if inspected.get(str(candidate))==stamp:continue
                proof=package_proof(required,candidate)
                if proof and proof['launcherSwapPending'] and pak_reader.sandbox_running():proof=None;continue
                if proof:break
                inspected[str(candidate)]=stamp
            except OSError:continue
            except (KeyError,AssertionError,ValueError,struct.error):inspected[str(candidate)]=stamp
        if proof:break
        status('waiting_for_shared_batch_package');time.sleep(2)
    with (ROOT/'build/release/bin/Sandbox.exe').open('rb') as f,mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ) as m:
        assert m.find(b'Kael V1')>=0,'Party menu changes are not built'
    pending=read(HERE/'pending-idle.json');frozen=read(ROOT/'content/data/kael-v1-frozen-20261204.json')['hero']
    def activate(d):
        v1=next(h for h in d['heroes'] if h['key']=='kaelV1');assert v1['poses']==frozen['poses']
        main=next(h for h in d['heroes'] if h['key']=='kael');idle=next(p for p in main['poses'] if p['pose']=='idle')
        allowed=copy.deepcopy(pending['before']);allowed.update(sharedFrameZero=True,frameZeroIn=True,frameZeroOut=True)
        assert idle in [pending['before'],pending['after'],allowed],'Preserve a newer idle'
        idle.clear();idle.update(pending['after'])
        connect_approved_new_actions(main['poses'])
    def active_poses(d):
        idle=next(p for p in d['poses'] if p['pose']=='idle')
        flagged=copy.deepcopy(pending['before']);flagged.update(sharedFrameZero=True,frameZeroIn=True,frameZeroOut=True)
        assert idle in [pending['before'],pending['after'],flagged],'Preserve a newer canonical V4 idle'
        idle.clear();idle.update(pending['after'])
        connect_approved_new_actions(d['poses'])
    atomic(ROOT/'content/data/kael-v4-poses.json',active_poses)
    atomic(ROOT/'build/scenes/roster.json',activate)
    def registry(d):
        for row in entries():
            old=next(s for s in d['sets'] if s.get('set')==row['set'])
            old.pop('unused',None);old.pop('pendingPackage',None)
        reconnect_registry(d)
    atomic(ROOT/'content/sprite-overrides.json',registry)
    sha=commit_activation();status('prepared_for_launcher_swap' if proof.get('launcherSwapPending') else 'published_after_shared_batch',
                                  package=proof,activationCommit=sha,V1Unchanged=True)
if __name__=='__main__':
    try:main()
    except Exception as e:status('review_required_newer_state_preserved',error=str(e));raise
