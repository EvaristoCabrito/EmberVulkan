from pathlib import Path
import struct,hashlib,json
ROOT=Path(__file__).resolve().parents[2]
HEADER=struct.Struct('<8sII7Q');ENTRY=struct.Struct('<4Q4I')
def toc(path):
 with path.open('rb') as f:
  h=list(HEADER.unpack(f.read(72)));assert h[0]==b'EMBERPAK' and h[1]==1
  f.seek(h[3]);rows=[list(ENTRY.unpack(f.read(48))) for _ in range(h[2])];f.seek(h[4]);names=f.read(h[5])
 return h,rows,names
base=ROOT/'build/ground/ground-v92-watchtower-foundations-ceiling.pak';donor=ROOT/'build/ground/ground-v89-cemiterio-watchtower-panoramas-v01.pak';out=ROOT/'build/ground/ground-v93-restored-missing-terrain.pak'
h,rows,names=toc(base);_,old,oldnames=toc(donor);ids={r[0] for r in rows};added=[r for r in old if r[0] not in ids];original=[r[:] for r in rows];assert len(added)==39 and len(rows)==392
with base.open('rb') as src,donor.open('rb') as oldfile,out.open('xb') as dst:
 dst.write(bytes(72));src.seek(72);remaining=h[3]-72
 while remaining:
  b=src.read(min(remaining,8*1024*1024));assert b;dst.write(b);remaining-=len(b)
 for r in added:
  e=r[:];name=oldnames[e[4]:e[4]+e[5]];oldfile.seek(e[1]);block=oldfile.read(e[2]);assert len(block)==e[2];e[1]=dst.tell();e[4]=len(names);names+=name;dst.write(block);rows.append(e)
 h[2]=len(rows);h[3]=dst.tell();h[6]=h[3]-72;rows.sort(key=lambda r:r[0]);dst.write(b''.join(ENTRY.pack(*r) for r in rows));h[4]=dst.tell();h[5]=len(names);dst.write(names);dst.seek(0);dst.write(HEADER.pack(*h))
_,result,ns=toc(out);lookup={e[0]:e for e in result};proof=[]
with out.open('rb') as fixed:
 for source,entries,snames in [(base,original,toc(base)[2]),(donor,added,oldnames)]:
  with source.open('rb') as f:
   for e in entries:
    r=lookup[e[0]];f.seek(e[1]);fixed.seek(r[1]);a=f.read(e[2]);b=fixed.read(r[2]);assert a==b and e[3]==r[3] and e[6:]==r[6:];proof.append({'asset':snames[e[4]:e[4]+e[5]].decode(),'source':str(source.relative_to(ROOT)),'storedSha256':hashlib.sha256(b).hexdigest()})
paths={ns[e[4]:e[4]+e[5]].decode() for e in result};board=json.loads((ROOT/'content/data/board.json').read_text(encoding='utf-8'));required={f"ground/layer/{v['key']}/{kind}.tex" for v in board['groundLayers'] for kind in ['color','normal','rough'] if v.get(kind)};assert not required-paths
(ROOT/'work/terrain-repair-20261203/package-proof.json').write_text(json.dumps({'preservedCurrent':392,'restored':39,'total':431,'requiredBoardTextures':len(required),'missingRequired':sorted(required-paths),'assets':proof},ensure_ascii=False,indent=1),encoding='utf-8')
print('Verified: all 392 current assets preserved byte for byte; 39 missing assets restored byte for byte; no required board textures missing. No Cooker or image generation used.')
