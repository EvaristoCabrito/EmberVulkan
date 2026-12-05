import copy,json
from pathlib import Path
ROOT=Path(r'C:\EmberEngineB');HERE=Path(__file__).resolve().parent
old=ROOT/'content/sprites/kael-v4';folder=ROOT/'content/sprites/kael-v4-fringe-r02';folder.mkdir(exist_ok=True)
for file,suffix,version in [('cut.json','','r02'),('cut-64-media.json','-64-media','media64-r02'),('cut-36-media.json','-36-media','media36-r02')]:
    d=json.loads((old/file).read_text(encoding='utf-8'));d.update(set='kael-v4-fringe-r02'+suffix,version=version)
    d['about']='Kael V4 idle only: remove studio-wall contamination from hair and shoulder edges. Full 0-142 movement, original colours, V1 and other moves unchanged.'
    d['clips'][0]['edgeDefringe']=dict(reach=3,inside=3,minsep=30,region=[611,0,1437,444])
    assert d['clips'][0]['first']==0 and d['clips'][0]['last']==142
    p=folder/file
    if p.exists():assert json.loads(p.read_text(encoding='utf-8'))==d
    else:p.write_text(json.dumps(d,ensure_ascii=False,indent=1)+'\n',encoding='utf-8')
run=ROOT/'build/video-cut/kael-v4-20261204/finish_idle.py'
s=run.read_text(encoding='utf-8')
s=s.replace("FOLDER=ROOT/'content/sprites/kael-v4'","FOLDER=ROOT/'content/sprites/kael-v4-fringe-r02'")
s=s.replace("NAMES=['kael-v4','kael-v4-64-media','kael-v4-36-media','kael-v4-cine-media']","NAMES=['kael-v4-fringe-r02','kael-v4-fringe-r02-64-media','kael-v4-fringe-r02-36-media','kael-v4-fringe-r02-cine-media']")
s=s.replace("set='kael-v4',version='r01',cut='content/sprites/kael-v4/cut.json'","set='kael-v4-fringe-r02',version='r02',cut='content/sprites/kael-v4-fringe-r02/cut.json'")
s=s.replace("set='kael-v4-'+suffix","set='kael-v4-fringe-r02-'+suffix")
s=s.replace("cut='content/sprites/kael-v4/cut-'+suffix+'.json'","cut='content/sprites/kael-v4-fringe-r02/cut-'+suffix+'.json'")
s=s.replace("'set':'kael-v4'","'set':'kael-v4-fringe-r02'")
s=s.replace("idle['set']=='kael-v4'","idle['set']=='kael-v4-fringe-r02'")
s=s.replace("HERE/'idle'","ROOT/'build/video-cut/kael-v4-20261204/idle'")
s=s.replace("HERE/'idle/alpha-0000.png'","ROOT/'build/video-cut/kael-v4-20261204/idle/alpha-0000.png'")
s=s.replace("reason='Kael V4 new idle; preserve complete frozen V1'","reason='Kael V4 idle r02: hair and shoulder fringe correction only'")
(HERE/'finish_idle.py').write_text(s,encoding='utf-8')
print('Separate r02 specs prepared; existing mattes reused; original r01 preserved.')
