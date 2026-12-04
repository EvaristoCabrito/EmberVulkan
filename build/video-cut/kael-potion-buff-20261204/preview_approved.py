"""Display the finished approved native sprites; no extra light or colour treatment."""
import json,subprocess
from pathlib import Path
ROOT=Path(r'C:\EmberEngineB');HERE=Path(__file__).resolve().parent
folder=ROOT/'content/sprites/kael-v3-potion-buff-natural-r07'
spec=json.loads((folder/'cut.json').read_text());result=json.loads((folder/'cut-result.json').read_text())['clips']
for c in spec['clips']:
    p=result[c['clip']];u=spec['figureUnits']/c['figurePx']
    y=round(c['floorRow']-(p['nat'][1]-1-p['box']['foot']/u))
    pattern=str(ROOT/p['pattern'].replace('{}','%d'))
    output=HERE/f"{c['pose']}-approved-natural-r07.mp4"
    graph=f'color=c=0x191919:s=2022x1080:r=24[bg];[bg][0:v]overlay=x=(W-w)/2:y={y}:shortest=1,scale=1280:-2,pad=1280:720:0:(720-ih)/2:color=0x191919'
    subprocess.run(['ffmpeg','-y','-v','error','-framerate','24','-start_number','1','-i',pattern,
                    '-filter_complex',graph,'-frames:v','94','-an','-c:v','libx264','-preset','fast','-crf','18',
                    '-pix_fmt','yuv420p',str(output)],check=True)
    print(output,flush=True)
