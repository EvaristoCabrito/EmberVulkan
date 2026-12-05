import importlib.util,json
from pathlib import Path
import numpy as np
from PIL import Image,ImageDraw,ImageOps
ROOT=Path(r'C:\EmberEngineB');HERE=Path(__file__).resolve().parent
sp=importlib.util.spec_from_file_location('vs',ROOT/'tools/scripts/sprites/video_sprite.py');m=importlib.util.module_from_spec(sp);sp.loader.exec_module(m)
base=ROOT/'build/video-cut/kael-v4-20261204';out=Image.new('RGB',(1600,1500),'#181818');draw=ImageDraw.Draw(out)
for row,i in enumerate([15,30,45]):
    rgb=np.asarray(Image.open(base/'idle'/f'src-{i:04d}.png').convert('RGB'));a=np.asarray(Image.open(base/'idle'/f'alpha-{i:04d}.png'))
    old=np.asarray(Image.open(ROOT/'content/sprites/kael-v4/base-r01'/f'base-{i+1}.png').convert('RGBA'))
    plate=m.backdrop_plate(np.array([rgb]),np.array([a]))[14:1060,611:1437]
    key=dict(reach=3,inside=3,minsep=30,region=[0,0,826,430])
    fixed=m.edge_defringe(old,plate,key).astype('uint8')
    Image.fromarray(fixed).save(HERE/f'trial-{i}.png')
    assert np.array_equal(fixed[430:],old[430:])
    for col,(label,arr) in enumerate([('CURRENT',old),('EDGE CLEANUP',fixed)]):
        im=Image.fromarray(arr).crop((100,0,750,440));im=ImageOps.contain(im,(790,465))
        bg=Image.new('RGBA',(800,465),(24,24,24,255));bg.alpha_composite(im,((800-im.width)//2,0))
        out.paste(bg.convert('RGB'),(col*800,row*500+25));draw.text((col*800+10,row*500+5),f'{label} / {i}',fill='white')
out.save(HERE/'before-after.jpg',quality=97)
(HERE/'trial-profile.json').write_text(json.dumps(key,indent=2))
