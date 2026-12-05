from pathlib import Path
ROOT=Path(r'C:\EmberEngineB');HERE=Path(__file__).resolve().parent;OLD=ROOT/'build/video-cut/kael-v4-20261204'
(HERE/'publish_after_batch.py').write_text((OLD/'publish_after_batch.py').read_text(encoding='utf-8'),encoding='utf-8')
s=(OLD/'check_native_colors.py').read_text(encoding='utf-8')
s=s.replace('content/sprites/kael-v4/cut-result.json','content/sprites/kael-v4-fringe-r02/cut-result.json')
s=s.replace("HERE/'idle/","ROOT/'build/video-cut/kael-v4-20261204/idle/")
s=s.replace("HERE/'idle'/","ROOT/'build/video-cut/kael-v4-20261204/idle'/")
(HERE/'check_native_colors.py').write_text(s,encoding='utf-8')
