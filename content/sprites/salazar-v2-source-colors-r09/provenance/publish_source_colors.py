"""Publish reviewed original-color Salazar art after a real batch package. Never cooks."""
from pathlib import Path
import json,struct,time,os,ctypes,subprocess,sys
from ctypes import wintypes
R=Path(__file__).resolve().parents[3];H=Path(__file__).resolve().parent;PAK=R/'build/sprites/battle.pak';SET='salazar-v2-source-colors-r09'
def read(p):return json.loads(Path(p).read_text(encoding='utf-8'))
def status(**kw):(H/'publication-status.json').write_text(json.dumps(kw,indent=1)+'\n',encoding='utf-8')
def packed(required):
 try:
  kernel=ctypes.WinDLL('kernel32',use_last_error=True);kernel.CreateFileW.argtypes=[wintypes.LPCWSTR,wintypes.DWORD,wintypes.DWORD,ctypes.c_void_p,wintypes.DWORD,wintypes.DWORD,wintypes.HANDLE];kernel.CreateFileW.restype=wintypes.HANDLE;kernel.CloseHandle.argtypes=[wintypes.HANDLE];handle=kernel.CreateFileW(str(PAK),0x80000000,0,None,3,0x80,None)
  if handle==ctypes.c_void_p(-1).value:return False
  kernel.CloseHandle(handle)
  with PAK.open('rb') as f:
   head=struct.unpack('<8sII7Q',f.read(72));size=PAK.stat().st_size
   if head[3]+head[2]*48>size or head[4]+head[5]>size or head[5]>100_000_000:return False
   f.seek(head[4]);names=f.read(head[5]);f.seek(head[3]);rows=f.read(head[2]*48)
  found=set()
  for i in range(head[2]):
   e=struct.unpack_from('<4Q4I',rows,i*48);found.add(names[e[4]:e[4]+e[5]].decode())
  return all(f'sprites/{s}/{c}.{ext}' in found for s,clips in required.items() for c in clips for ext in ['clip','full','tail'])
 except (OSError,ValueError,struct.error,UnicodeDecodeError):return False

def edit(path,fn):
 p=R/path
 for _ in range(30):
  old=p.read_bytes();d=json.loads(old);fn(d);new=(json.dumps(d,ensure_ascii=False,indent=None if p.name=='roster.json' else 1)+'\n').encode()
  if b'\r\n' in old:new=new.replace(b'\n',b'\r\n')
  if p.read_bytes()!=old:time.sleep(.1);continue
  tmp=p.with_name(p.name+'.salazar-colors.tmp');tmp.write_bytes(new)
  if p.read_bytes()!=old:tmp.unlink();continue
  os.replace(tmp,p);return
 raise RuntimeError('Concurrent edits preserved: '+str(p))

def commit_activation():
 env=os.environ.copy();env['GIT_INDEX_FILE']=str(H/'publication.git-index')
 def git(*a,input=None):return subprocess.run(['git',*a],input=input,capture_output=True,env=env,check=True).stdout
 base=git('rev-parse','HEAD').decode().strip();git('read-tree',base);path='content/sprite-overrides.json';d=json.loads(git('show',base+':'+path));entry=next(e for e in d['sets'] if e.get('set')==SET);entry.pop('unused',None);entry.pop('pendingPackage',None);blob=git('hash-object','-w','--stdin',input=(json.dumps(d,ensure_ascii=False,indent=1)+'\n').encode()).decode().strip();git('update-index','--add','--cacheinfo',f'100644,{blob},{path}');git('update-index','--assume-unchanged','-z','--stdin',input=git('ls-files','-z'))
 changed=subprocess.run(['git','diff','--cached','--quiet'],env=env).returncode
 if changed:git('-c','status.showUntrackedFiles=no','commit','-m','Activate original-color Salazar animations after batch package verification')
 return git('rev-parse','HEAD').decode().strip()

def main():
 assert (H/'assets-commit.json').exists() and (H/'pending-proof.json').exists(),'Review, scoped registration and asset commit must finish first';proof=read(H/'pending-proof.json');required=proof['requiredClips'];rows=read(H/'pending-pose-rows.json');last=None
 status(stage='waiting_for_batch_package',cookedByThisJob=False,clips=17,requiredClips=required)
 while True:
  stamp=(PAK.stat().st_size,PAK.stat().st_mtime_ns) if PAK.exists() else None
  if stamp==last and packed(required):break
  last=stamp;time.sleep(30)
 current=read(R/'build/scenes/roster.json');hero=next(h for h in current['heroes'] if h['key']=='salazar')
 for row in rows:
  index=row['index'];now=hero['poses'][index] if index is not None and index<len(hero['poses']) else next((p for p in hero['poses'] if p['pose']==row['after']['pose']),None)
  if now not in [row['before'],row['after']]:raise RuntimeError('Newer Salazar pose preserved: '+row['after']['pose'])
 def activate(d):
  e=next(e for e in d['sets'] if e.get('set')==SET);e.pop('unused',None);e.pop('pendingPackage',None)
 edit(Path('content/sprite-overrides.json'),activate)
 def roster(d):
  h=next(h for h in d['heroes'] if h['key']=='salazar')
  for row in rows:
   index=row['index']
   if index is None:
    p=next((p for p in h['poses'] if p['pose']==row['after']['pose']),None)
    if p is None:h['poses'].append(row['after'])
    elif p!=row['after']:raise RuntimeError('Newer reaction preserved')
   else:
    if h['poses'][index] not in [row['before'],row['after']]:raise RuntimeError('Concurrent pose edit preserved')
    h['poses'][index]=row['after']
 edit(Path('build/scenes/roster.json'),roster)
 state={'stage':'published','cookedByThisJob':False,'packageBytes':PAK.stat().st_size,'allRequiredClipsVerified':True,'poses':len(rows),'colors':'original source RGB; no matching or normalization','activationCommitPending':True};status(**state)
 if '--commit-activation' in sys.argv:
  try:state.update(activationCommit=commit_activation(),activationCommitPending=False)
  except Exception as error:state['activationCommitError']=str(error)
 status(**state);print(json.dumps(state),flush=True)
if __name__=='__main__':
 try:main()
 except Exception as e:status(stage='review_needed_newer_state_preserved',error=str(e),cookedByThisJob=False);raise
