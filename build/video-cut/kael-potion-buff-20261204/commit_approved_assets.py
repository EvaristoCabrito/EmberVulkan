"""Commit only the reviewed Kael assets, their scoped registration and required hooks."""
import json,hashlib,sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from scoped_commit import ROOT,HERE,commit
from register_approved import NAMES

def insert_current(path,marker,anchor):
    current=(ROOT/path).read_text(encoding='utf-8').replace('\r\n','\n')
    start=current.index(marker);end=current.index(anchor,start)
    block=current[start:end]
    def apply(data):
        text=data.decode().replace('\r\n','\n');assert text.count(anchor)==1
        if marker in text:
            a=text.index(marker);b=text.index(anchor,a);text=text[:a]+block+text[b:]
        else:text=text.replace(anchor,block+anchor,1)
        return text.encode()
    return apply

def idle_anchor_hook():
    path=ROOT/'tools/scripts/sprites/apply_sprite_overrides.py'
    current=path.read_text(encoding='utf-8').replace('\r\n','\n')
    marker='        if st.get("sharedZeroIdle"):'
    block=current[current.index(marker):current.index('        idle_clip = st["poses"].get("idle")')]
    anchor='            hero["reversed"] = bool(st["heroReversed"])\n'
    def apply(data):
        text=data.decode().replace('\r\n','\n');assert text.count(anchor)==1
        if block in text:text=text.replace(block,'',1)
        else:assert marker not in text,'Preserve an independently edited idle hook'
        return text.replace(anchor,anchor+block,1).encode()
    return apply

def main():
    assert json.loads((HERE/'approved-status.json').read_text())['stage']=='approved_cuts_complete_not_applied'
    assert (HERE/'pending-package-proof.json').exists() and (HERE/'approved-native-pixel-proof.json').exists()
    expected=json.loads((HERE/'approved-profile-proof.json').read_text())['profileSHA256']
    assert hashlib.sha256((ROOT/'tools/scripts/sprites/source_screen_key.py').read_bytes()).hexdigest()==expected
    transforms={
      'tools/scripts/sprites/video_sprite.py':insert_current('tools/scripts/sprites/video_sprite.py',
         '        elif c.get("lightKey", {}).get("sourceScreen"):', '        elif "lightKey" in c:'),
      'tools/scripts/sprites/apply_sprite_overrides.py':idle_anchor_hook(),
      'apps/sandbox/MapStage-target-area-terrain-v01.h':insert_current('apps/sandbox/MapStage-target-area-terrain-v01.h',
         '    // Optional action art: using a consumable item', '    const auto* connectionPose =')}
    marker='### Luz gravada sobre parede clara:';anchor='### O padrão do Familiar Base'
    transforms['docs/SPRITE_STANDARD.md']=insert_current('docs/SPRITE_STANDARD.md',marker,anchor)
    actual=json.loads((ROOT/'content/sprite-overrides.json').read_text(encoding='utf-8'))
    entries=[e for e in actual['sets'] if e.get('set') in NAMES];assert len(entries)==4
    def registry(data):
        d=json.loads(data)
        for entry in entries:
            old=next((x for x in d['sets'] if x.get('set')==entry['set']),None)
            if old is None:d['sets'].append(entry)
            else:
                assert {k:v for k,v in old.items() if k not in ['unused','pendingPackage']}=={k:v for k,v in entry.items() if k not in ['unused','pendingPackage']}
        return (json.dumps(d,ensure_ascii=False,indent=1)+'\n').encode()
    transforms['content/sprite-overrides.json']=registry
    files=list((ROOT/'content/sprites/kael-v3-potion-buff-natural-r07').rglob('*'))
    files=[p for p in files if p.is_file() and not p.name.endswith('.tmp')]
    files += [ROOT/'tools/scripts/sprites/source_screen_key.py']
    files += [HERE/p for p in ['finish_approved.py','register_approved.py','publish_after_batch.py','scoped_commit.py',
                               'commit_approved_assets.py','verify_approved.py','preview_approved.py',
                               'approved-profile-proof.json','approved-native-pixel-proof.json',
                               'approved-quality-validation.json','pending-package-proof.json','pending-pose-rows.json',
                               'scan-report.json','review-decision.json','git-scope-check.json']]
    files += [HERE/'gold-core-test-r07'/f'magic-{i:02d}.png' for i in [0,25,55,70,85,93]]
    files.append(HERE/'gold-core-test-r07/dark-25.png')
    sha=commit('Add approved natural Kael item-use and golden buff/debuff animations',transforms,files)
    proof=dict(commit=sha,approvedSet=NAMES[0],registeredSets=NAMES,cookedByThisTask=False,sourceColors=True)
    (HERE/'assets-commit.json').write_text(json.dumps(proof,indent=2));print(json.dumps(proof),flush=True)

if __name__=='__main__':main()
