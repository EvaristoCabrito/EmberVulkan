"""Activate only these approved Kael poses after a verified batch package. Never cooks."""
import copy,ctypes,json,mmap,os,struct,subprocess,sys,time
from pathlib import Path
from ctypes import wintypes
sys.path.insert(0,str(Path(__file__).resolve().parent))
from register_approved import ROOT,HERE,NAMES,atomic,read

PAK=ROOT/'build/sprites/battle.pak'
DLL=Path(r'C:\Program Files\Git\mingw64\bin\libzstd.dll')
_search=os.add_dll_directory(str(DLL.parent))
_zstd=ctypes.CDLL(str(DLL))
_zstd.ZSTD_decompress.argtypes=[ctypes.c_void_p,ctypes.c_size_t,ctypes.c_void_p,ctypes.c_size_t]
_zstd.ZSTD_decompress.restype=ctypes.c_size_t
_zstd.ZSTD_isError.argtypes=[ctypes.c_size_t];_zstd.ZSTD_isError.restype=ctypes.c_uint

def status(**fields):
    (HERE/'publication-status.json').write_text(json.dumps(fields,indent=2),encoding='utf-8')

def review_allows_activation():
    d=read(HERE/'review-decision.json')
    return (d['decision'] in ['approved_reference','approved_full_sequence']
            and d.get('approvedReference')=='gold-core-test-r07/dark-25.png'
            and d.get('runtimeActivationAllowedAfterPackage') is True)

def exclusive_reader(path):
    import msvcrt
    kernel=ctypes.WinDLL('kernel32',use_last_error=True)
    kernel.CreateFileW.argtypes=[wintypes.LPCWSTR,wintypes.DWORD,wintypes.DWORD,ctypes.c_void_p,wintypes.DWORD,wintypes.DWORD,wintypes.HANDLE]
    kernel.CreateFileW.restype=wintypes.HANDLE
    # Read alongside the game, deny writers, and allow the launcher's atomic rename.
    handle=kernel.CreateFileW(str(path),0x80000000,5,None,3,0x80,None)
    if handle==ctypes.c_void_p(-1).value:raise OSError('Package busy or not present')
    return os.fdopen(msvcrt.open_osfhandle(handle,os.O_RDONLY|os.O_BINARY),'rb')

def package_proof(required,pak_path=None):
    pak_path=Path(pak_path) if pak_path is not None else PAK
    with exclusive_reader(pak_path) as f:
        original=os.fstat(f.fileno());size=original.st_size
        h=struct.unpack('<8sII7Q',f.read(72))
        if h[0]!=b'EMBERPAK' or h[1]!=1 or h[3]+h[2]*48>size or h[4]+h[5]>size or h[5]>100_000_000:
            return None
        f.seek(h[4]);names=f.read(h[5]);f.seek(h[3]);table=f.read(h[2]*48)
        entries={}
        for i in range(h[2]):
            e=struct.unpack_from('<4Q4I',table,i*48)
            entries[names[e[4]:e[4]+e[5]].decode()]=e
        def data(name,limit):
            e=entries[name]
            assert e[1]+e[2]<=size and e[3]<=limit
            f.seek(e[1]);raw=f.read(e[2])
            if e[6]==0:return raw
            assert e[6]==1
            dst=ctypes.create_string_buffer(e[3]);src=ctypes.create_string_buffer(raw)
            n=_zstd.ZSTD_decompress(dst,e[3],src,len(raw))
            assert not _zstd.ZSTD_isError(n) and n==e[3]
            return dst.raw
        required_names=[f'sprites/{s}/{c}.{ext}' for s,clips in required.items() for c in clips for ext in ['clip','full','tail']]
        if not all(n in entries for n in required_names):return None
        roster=data('sprites/roster',10_000_000)
        magic,version,count,_=struct.unpack_from('<4I',roster)
        assert magic==0x52545352 and version==1 and len(roster)==16+8*count
        ids=set(struct.unpack_from('<'+str(count)+'Q',roster,16))
        verified={}
        for s,clips in required.items():
            for c,expected in clips.items():
                name=f'sprites/{s}/{c}'
                raw=data(name+'.clip',192)
                assert len(raw)==192
                values=struct.unpack_from('<14IfI',raw)
                full_id,tail_id,full_bytes,tail_bytes=struct.unpack_from('<4Q',raw,64)
                assert values[0]==0x50494C43 and values[1]==1 and values[2]==expected and values[13]==2
                assert abs(values[2]/values[14]-94/24)<.001
                assert entries[name+'.clip'][0] in ids
                assert full_id==entries[name+'.full'][0] and tail_id==entries[name+'.tail'][0]
                assert full_bytes==entries[name+'.full'][3] and tail_bytes==entries[name+'.tail'][3]
                assert all(entries[name+'.'+x][1]+entries[name+'.'+x][2]<=size for x in ['full','tail'])
                verified[name]=dict(frames=values[2],fps=values[14],seconds=values[2]/values[14])
        current=pak_path.stat()
        assert (current.st_size,current.st_mtime_ns,current.st_ino)==(original.st_size,original.st_mtime_ns,original.st_ino)
        return dict(bytes=size,mtimeNs=original.st_mtime_ns,clips=verified,path=str(pak_path),
                    launcherSwapPending=pak_path.name=='battle-new.pak')

def sandbox_running():
    out=subprocess.run(['tasklist','/FI','IMAGENAME eq Sandbox.exe','/FO','CSV','/NH'],
                       capture_output=True,text=True,creationflags=0x08000000).stdout
    return 'sandbox.exe' in out.lower()

def compiled_wiring():
    path=ROOT/'build/release/bin/Sandbox.exe'
    with path.open('rb') as f,mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ) as m:
        assert m.find(b'nonDamageSkill')>=0,'The compiled action selector is missing'

def v4_poses_path():
    policy=ROOT/'content/sprites/kael-v4/version-policy.json'
    path=ROOT/'content/data/kael-v4-poses.json'
    return path if policy.exists() and path.exists() and read(policy).get('mainHeroKey')=='kael' else None

def approved_into_v4(poses,rows):
    idle=next(p for p in poses if p['pose']=='idle')
    assert idle.get('fromZero'),'Preserve the current V4 idle and its connection anchor'
    idle.update(sharedFrameZero=True,frameZeroIn=True,frameZeroOut=True)
    for row in rows:
        if row['pose']=='idle':continue
        p=next((p for p in poses if p['pose']==row['pose']),None)
        if p is not None:assert p.get('set')==row['after']['set'],'Preserve a newer action version'
        after=copy.deepcopy(row['after']);after['idleReturn']=idle.get('zeroFrame',0)
        if p is None:poses.append(after)
        else:p.clear();p.update(after)

def registry_anchor(d):
    path=v4_poses_path()
    if path is None:return
    idle=next(p for p in read(path)['poses'] if p['pose']=='idle')
    entry=next(e for e in d['sets'] if e.get('set')==NAMES[0])
    entry['idleReturn']={p:idle.get('zeroFrame',0) for p in ['potion','nonDamageSkill']}

def commit_activation():
    from scoped_commit import commit
    def activate(data):
        d=json.loads(data)
        for name in NAMES:
            entry=next(x for x in d['sets'] if x.get('set')==name)
            entry.pop('unused',None);entry.pop('pendingPackage',None)
        registry_anchor(d)
        return (json.dumps(d,ensure_ascii=False,indent=1)+'\n').encode()
    transforms={'content/sprite-overrides.json':activate}
    if v4_poses_path() is not None:
        def canonical(data):
            d=json.loads(data);approved_into_v4(d['poses'],read(HERE/'pending-pose-rows.json'))
            return (json.dumps(d,ensure_ascii=False,indent=1)+'\n').encode()
        transforms['content/data/kael-v4-poses.json']=canonical
    return commit('Activate approved natural Kael item and buff poses after batch verification',transforms)

def main():
    assert (HERE/'assets-commit.json').exists() and (HERE/'pending-package-proof.json').exists()
    required=read(HERE/'pending-package-proof.json')['requiredClips']
    inspected={}
    while True:
        if not review_allows_activation():
            status(stage='awaiting_new_review_not_published',cookedByThisTask=False)
            return
        proof=None
        for candidate in [PAK,PAK.with_name('battle-new.pak')]:
            try:
                st=candidate.stat();stamp=(st.st_size,st.st_mtime_ns)
                if inspected.get(str(candidate))==stamp:continue
                proof=package_proof(required,candidate)
                if proof and proof['launcherSwapPending'] and sandbox_running():proof=None;continue
                if proof:break
                inspected[str(candidate)]=stamp
            except OSError:continue
            except (KeyError,AssertionError,ValueError,struct.error):inspected[str(candidate)]=stamp
        if proof:break
        status(stage='waiting_for_batch_package',cookedByThisTask=False,sourceColors=True,requiredClips=required)
        if '--once' in sys.argv:return
        time.sleep(2)
    compiled_wiring();rows=read(HERE/'pending-pose-rows.json')
    assert review_allows_activation()
    def activate_roster(d):
        h=next(x for x in d['heroes'] if x['key']=='kael')
        if v4_poses_path() is not None:
            approved_into_v4(h['poses'],rows)
            return
        for row in rows:
            p=next((x for x in h['poses'] if x['pose']==row['pose']),None)
            if p not in [row['before'],row['after']]:raise RuntimeError('A newer Kael pose is preserved: '+row['pose'])
        for row in rows:
            p=next((x for x in h['poses'] if x['pose']==row['pose']),None)
            if p is None:h['poses'].append(row['after'])
            else:p.clear();p.update(row['after'])
    atomic(ROOT/'build/scenes/roster.json',activate_roster)
    if v4_poses_path() is not None:
        atomic(v4_poses_path(),lambda d:approved_into_v4(d['poses'],rows))
    def activate_registry(d):
        for name in NAMES:
            e=next(x for x in d['sets'] if x.get('set')==name)
            e.pop('unused',None);e.pop('pendingPackage',None)
        registry_anchor(d)
    atomic(ROOT/'content/sprite-overrides.json',activate_registry)
    result=dict(stage='prepared_for_launcher_swap' if proof.get('launcherSwapPending') else 'published_after_batch',cookedByThisTask=False,sourceColors=True,package=proof,
                poses=['potion','nonDamageSkill'],idleArtworkUnchanged=True,activationCommitPending=True)
    status(**result)
    if '--commit-activation' in sys.argv:
        result.update(activationCommit=commit_activation(),activationCommitPending=False)
        status(**result)
    print(json.dumps(result),flush=True)

if __name__=='__main__':
    try:main()
    except Exception as e:
        status(stage='review_required_newer_state_preserved',error=str(e),cookedByThisTask=False)
        raise
