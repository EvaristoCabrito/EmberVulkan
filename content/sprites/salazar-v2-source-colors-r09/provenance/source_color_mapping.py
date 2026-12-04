from pathlib import Path
import json,importlib.util
import numpy as np
from PIL import Image
from scipy.stats import spearmanr
from scipy import ndimage
R=Path.cwd();H=R/'build/video-cut/salazar-new-20261203'
def crop(a,x,y,w,h):
 out=np.zeros((h,w)+a.shape[2:],a.dtype);x0=max(0,x);y0=max(0,y);x1=min(a.shape[1],x+w);y1=min(a.shape[0],y+h)
 if x1>x0 and y1>y0:out[y0-y:y1-y,x0-x:x1-x]=a[y0:y1,x0:x1]
 return out
def mapping(c,r,units=2.594):
 n=r['frames'];start=r.get('loopFirst',r['first']);indices=sorted(set([0,n//2,n-1]));nw,nh=r['nat'];upp=units/r['figurePx'];y=round(r.get('bootRow',c.get('floorRow'))-(nh-1-r['box']['foot']/upp));samples=[];guesses=[]
 for k in indices:
  a=np.asarray(Image.open(R/c['src']/f'alpha-{start+k:04d}.png').convert('L'));target=np.asarray(Image.open(R/r['pattern'].replace('{}',str(k+1))).convert('RGBA'));sx=np.nonzero(a>128)[1];tx=np.nonzero(target[:,:,3]>128)[1];guesses.append(int(sx.min()-tx.min()));samples.append((k,a,target))
 guess=round(float(np.median(guesses)));scores=[]
 for x in range(guess-12,guess+13):
  score=0
  for k,a,t in samples:
   b=crop(a,x,y,nw,nh).astype(float)[::3,::3];score+=float(np.mean((b-t[::3,::3,3])**2))
  scores.append((score,x))
 scores.sort();x=scores[0][1];checks=[]
 for k,a,t in samples:
  p=np.asarray(Image.open(R/c['src']/f'src-{start+k:04d}.png').convert('RGB'));p=crop(p,x,y,nw,nh);aa=crop(a,x,y,nw,nh);mask=(aa>=250)&(t[:,:,3]>=250);mask &= ndimage.distance_transform_edt(t[:,:,3]>=128)>8;mask[::4,::4] &= True;ys,xs=np.nonzero(mask);sel=np.arange(0,len(ys),max(1,len(ys)//4000));ys=ys[sel];xs=xs[sel];rho=[]
  for ch in range(3):rho.append(float(spearmanr(p[ys,xs,ch],t[ys,xs,ch]).statistic))
  checks.append({'frame':start+k,'rankCorrelation':rho})
 return {'origin':[x,y],'alphaMSE':scores[0][0],'secondBestMSE':scores[1][0],'checks':checks}
if __name__=='__main__':
 proof={}
 for folder,name in [('salazar-v2','base'),('salazar-v2','atk'),('salazar-v2','death'),('salazar-v2','move-down-left'),('salazar-v2-new-20261203-r06','move-left'),('salazar-v2-new-20261203-r06','block')]:
  F=R/'content/sprites'/folder;s=json.loads((F/'cut.json').read_text(encoding='utf-8'));c=next(c for c in s['clips'] if c['clip']==name);r=json.loads((F/'cut-result.json').read_text(encoding='utf-8'))['clips'][name];v=mapping(c,r,s['figureUnits']);proof[folder+'/'+name]=v;print(folder,name,json.dumps(v),flush=True)
 (H/'source-color-mapping-tests.json').write_text(json.dumps(proof,indent=1)+'\n')
