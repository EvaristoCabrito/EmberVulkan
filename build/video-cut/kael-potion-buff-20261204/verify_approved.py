"""Verify full cuts and exact visible pixels against the user-approved test."""
import importlib.util,json,sys
from pathlib import Path
import numpy as np
from PIL import Image,ImageDraw
ROOT=Path(r'C:\EmberEngineB');HERE=Path(__file__).resolve().parent
FOLDER=ROOT/'content/sprites/kael-v3-potion-buff-natural-r07'
sys.path.insert(0,str(ROOT/'tools/scripts/sprites'))
sp=importlib.util.spec_from_file_location('sprite_verify',ROOT/'tools/scripts/sprites/video_sprite.py')
m=importlib.util.module_from_spec(sp);sp.loader.exec_module(m)
spec=json.loads((FOLDER/'cut.json').read_text());info=json.loads((FOLDER/'cut-result.json').read_text())['clips']
c=next(x for x in spec['clips'] if x['pose']=='nonDamageSkill');p=info['nonDamageSkill']
a=np.asarray(Image.open(ROOT/c['src']/'alpha-0000.png'))
t=m.hood_top(a);xs=np.nonzero((a[t+20:t+120]>128).any(0))[0];hood=(xs.min()+xs.max())/2
u=spec['figureUnits']/c['figurePx'];w,h=p['nat']
x0=round(hood-p['bodyAt']/u-w/2);y0=round(c['floorRow']-(h-1-p['box']['foot']/u))
proof={}
for i in (0,25,55,70,85,93):
    expected=np.asarray(Image.open(HERE/'gold-core-test-r07'/f'magic-{i:02d}.png').convert('RGBA'))
    actual=np.asarray(Image.open(ROOT/p['pattern'].format(i+1)).convert('RGBA'))
    canvas=np.zeros_like(expected);l,top=max(0,x0),max(0,y0);right,bottom=min(1920,x0+w),min(1080,y0+h)
    canvas[top:bottom,l:right]=actual[top-y0:bottom-y0,l-x0:right-x0]
    assert np.array_equal(canvas[...,3],expected[...,3]),f'Alpha changed: {i}'
    mask=expected[...,3]>0
    assert np.array_equal(canvas[...,:3][mask],expected[...,:3][mask]),f'Visible colors changed: {i}'
    proof[i]=dict(alphaExact=True,visibleRGBExact=True)
(HERE/'approved-native-pixel-proof.json').write_text(json.dumps(proof,indent=2))

for name,p in info.items():
    sheet=Image.new('RGB',(1920,1440),(25,25,25));draw=ImageDraw.Draw(sheet)
    for i in range(94):
        im=Image.open(ROOT/p['pattern'].format(i+1)).convert('RGBA')
        im.thumbnail((240,105),Image.Resampling.LANCZOS)
        x=(i%8)*240+(240-im.width)//2;y=(i//8)*120+15
        sheet.paste(im,(x,y),im);draw.text(((i%8)*240+4,(i//8)*120+2),str(i),fill='white')
    sheet.save(HERE/f'{name}-all94-approved.png')
print(json.dumps(dict(nativeReferenceExact=True,framesChecked=list(proof))),flush=True)
