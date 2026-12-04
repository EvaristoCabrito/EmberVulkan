"""Commit owned files/hunks while preserving other agents' staged and unstaged work."""
import json,os,subprocess,time
from pathlib import Path

ROOT=Path(r'C:\EmberEngineB'); HERE=Path(__file__).resolve().parent
def git(*args,env=None,input=None,check=True):
    return subprocess.run(['git',*args],cwd=ROOT,input=input,stdout=subprocess.PIPE,stderr=subprocess.PIPE,env=env,check=check).stdout
def blob(data):return git('hash-object','-w','--stdin',input=data).decode().strip()
def at(ref,path):
    p=subprocess.run(['git','show',ref+':'+path],cwd=ROOT,stdout=subprocess.PIPE,stderr=subprocess.PIPE)
    return p.stdout if p.returncode==0 else None
def stage(env,items):
    rows=''.join(f'100644 {sha}\t{path}\n' for path,sha in items.items()).encode()
    if rows:git('update-index','--add','--index-info',env=env,input=rows)

def commit(message,transforms,files=()):
    files=[Path(p).resolve() for p in files]
    paths=[p.relative_to(ROOT).as_posix() for p in files]
    for p in files:assert p.is_file() and ROOT in p.parents
    hashes=git('hash-object','-w','--stdin-paths',input=('\n'.join(paths)+'\n').encode()).decode().splitlines() if paths else []
    owned=dict(zip(paths,hashes));assert len(owned)==len(paths)
    index=Path(git('rev-parse','--git-path','index').decode().strip())
    if not index.is_absolute():index=ROOT/index
    lock=index.with_name(index.name+'.lock');fd=None
    for _ in range(100):
        try:fd=os.open(lock,os.O_WRONLY|os.O_CREAT|os.O_EXCL);break
        except FileExistsError:time.sleep(.1)
    if fd is None:raise RuntimeError('Git index is busy; no other staging was changed')
    renamed=False
    try:
        parent=git('rev-parse','HEAD').decode().strip()
        private=HERE/'assets-private.index';shadow=HERE/'preserved-staging.index'
        env=os.environ.copy();env['GIT_INDEX_FILE']=str(private)
        git('read-tree',parent,env=env)
        selected=dict(owned)
        for path,fn in transforms.items():selected[path]=blob(fn(at(parent,path)))
        stage(env,selected);tree=git('write-tree',env=env).decode().strip()
        # Patch the real staging snapshot independently: never replace another
        # agent's staged hunk with the current working file.
        shadow.write_bytes(index.read_bytes())
        shadowenv=os.environ.copy();shadowenv['GIT_INDEX_FILE']=str(shadow)
        normalized={};preserved=[]
        staged_entries={}
        for row in git('ls-files','--stage','-z',env=shadowenv).split(b'\0'):
            if not row:continue
            header,path=row.split(b'\t',1);mode,sha,stage_id=header.split()
            staged_entries[path.decode()]=(sha.decode(),int(stage_id))
        for path,sha in owned.items():
            entry=staged_entries.get(path)
            if entry and entry[1]!=0:raise RuntimeError('An unresolved owned path is preserved: '+path)
            if entry and entry[0]!=sha:
                old=at(parent,path);staged=git('show',':'+path,env=shadowenv)
                if staged!=old:raise RuntimeError('A separately staged edit is preserved: '+path)
            normalized[path]=sha
        for path,fn in transforms.items():
            if path in staged_entries and staged_entries[path][1]!=0:
                preserved.append(path);continue
            staged=git('show',':'+path,env=shadowenv,check=False)
            try:normalized[path]=blob(fn(staged or at(parent,path)))
            except (AssertionError,KeyError,UnicodeDecodeError):
                # Some earlier private commits left an older, separately staged
                # version without this feature's context. Preserve it verbatim;
                # never reset someone else's staging to the working tree.
                preserved.append(path)
        stage(shadowenv,normalized)
        if tree==git('rev-parse',parent+'^{tree}').decode().strip():result=parent
        else:
            result=git('commit-tree',tree,'-p',parent,'-m',message,env=env).decode().strip()
            git('update-ref','HEAD',result,parent)
        content=shadow.read_bytes()
        with os.fdopen(fd,'wb') as out:
            fd=None;out.write(content);out.flush();os.fsync(out.fileno())
        os.replace(lock,index);renamed=True
        (HERE/'index-preservation.json').write_text(json.dumps(dict(preservedStagedPaths=preserved,newOwnedPathsUpdated=len(owned)),indent=2))
        return result
    finally:
        if fd is not None:os.close(fd)
        if not renamed and lock.exists():lock.unlink()
