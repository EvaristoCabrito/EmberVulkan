from pathlib import Path
import os,subprocess
R=Path.cwd();env=os.environ.copy();env['GIT_INDEX_FILE']=str(R/'work/terrain-repair-20261203/private-index')
def git(*a,input=None):return subprocess.check_output(['git',*a],input=input,env=env)
base=git('rev-parse','HEAD').decode().strip();git('read-tree',base);git('update-index','--assume-unchanged','-z','--stdin',input=git('ls-files','-z'))
files=['JOGAR.bat','engine/render/UiArt.h','work/terrain-repair-20261203/restore_missing_ground_assets.py','work/terrain-repair-20261203/package-proof.json','work/terrain-repair-20261203/README.md']
rows=[]
for p in files:
 b=(R/p).read_bytes().replace(b'\r\n',b'\n');blob=git('hash-object','-w','--no-filters','--stdin',input=b).decode().strip();rows.append(f'100644 {blob}\t{p}\n')
git('update-index','--index-info',input=''.join(rows).encode());git('diff','--cached','--check');assert git('rev-parse','HEAD').decode().strip()==base;print(git('diff','--cached','--stat').decode());Path('work/terrain-repair-20261203/commit-base.txt').write_text(base)
