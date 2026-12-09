import os,subprocess
from pathlib import Path
r=Path('C:/EmberEngineB');e=os.environ.copy();e['GIT_INDEX_FILE']=str(r/'work/choices-camera-commit.index')
def out(args,env=None):return subprocess.check_output(['git',*args],cwd=r,env=env).decode().strip()
parent=out(['rev-parse','HEAD'])
# Verify the isolated tree still contains only the requested addition.
diff=out(['diff','--cached','--numstat'],e)
assert diff=='10\t0\tapps/sandbox/MapStage-target-area-terrain-v01.h',diff
tree=out(['write-tree'],e)
commit=out(['commit-tree',tree,'-p',parent,'-m','Expose cinematic combat camera switch in Escolhas'])
subprocess.run(['git','update-ref','-m','commit: Expose cinematic combat camera switch in Escolhas','HEAD',commit,parent],cwd=r,check=True)
subprocess.run(['git','lfs','post-commit'],cwd=r,check=True)
print(out(['show','--stat','--oneline','HEAD']))
