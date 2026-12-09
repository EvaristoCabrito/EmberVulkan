import os, subprocess
from pathlib import Path
root=Path('C:/EmberEngineB')
patch='work/choices-camera-only.patch'
def run(args,env=None): subprocess.run(['git',*args],cwd=root,env=env,check=True)
run(['apply','--check','--cached','--ignore-space-change',patch])
env=os.environ.copy();env['GIT_INDEX_FILE']=str(root/'work/choices-camera-commit.index')
run(['read-tree','HEAD'],env)
run(['apply','--cached','--ignore-space-change',patch],env)
run(['diff','--cached','--stat'],env)
run(['apply','--cached','--ignore-space-change',patch])
run(['commit','-m','Expose cinematic combat camera switch in Escolhas'],env)
