"""Put the Ashen Forest Crossing kit v01 (create_ashen_crossing_kit_v01.py) in the game.

  python -I tools/scripts/models/register_ashen_crossing_kit_v01.py

content/models/models.json and the editor catalogue gain `ember-ashen-<name>` (section Madeira Morta), with the measures the build
wrote in build/models-tmp/ashen/manifest.json. A piece with a fire of its own (none in v01) would carry it and a light.
Nothing else in either file is touched. Idempotent.
"""
import json
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
MODELS = ROOT / 'content/models/models.json'
CATALOG = ROOT / 'content/data/editor-catalog.json'
MANIFEST = ROOT / 'build/models-tmp/ashen/manifest.json'
SECTION = 'Madeira Morta'
FLAME = [1, 0.7, 0.36]  # the one colour of every fire (MapStage kFlameLightColor)


def register(models, catalog, manifest):
    """Adds the kit to the two tables (dicts, changed in place); returns the ids."""
    editor, decorations = catalog['editor'], catalog['decorations']
    ids = []
    for key, m in manifest.items():
        mid = f'ember-ashen-{key}'
        entry = {'id': mid, 'name': m['name'], 'kit': 'ashen', 'model': mid, 'file': f"/game/ember/ashen/{m['file']}", 'height': m['height'],
                 'width': m['width'], 'footprint': 'one', 'section': SECTION, 'blocks': m['blocks'], 'triangles': m['triangles']}
        models['models'] = [x for x in models['models'] if x['id'] != mid] + [entry]
        # Blender's (x, y, z up) -> the model's space in the game (x, z up -> y, -y -> z), from the model's own floor
        fire = [{'at': [round(f['at'][0], 4), round(f['at'][2] - m['base'], 4), round(-f['at'][1], 4)], 'height': f['height'],
                 'radius': f['radius'], 'turbulence': f['turbulence']} for f in m['fire']]
        light = None
        if fire:
            first = fire[0]
            light = {'color': FLAME, 'intensity': 5, 'radius': 3.5, 'flicker': 1, 'minHeight': round(first['at'][1] + first['height'] * 0.35, 3),
                     'offset': [round(first['at'][0] - m['centre'][0], 3), round(first['at'][2] + m['centre'][1], 3)]}
        decorations[mid] = {
            'name': m['name'], 'footprint': [{'dx': 0, 'dy': 0}], 'blockingFootprint': None, 'architectureSpan': False, 'architecture': False,
            'model3d': 'prop', 'model': {'model': mid, 'file': entry['file'], 'height': m['height']}, 'mirrorAlternate': False, 'exitKind': None,
            'size': {'w': m['width'], 'h': m['height']}, 'light': light, 'standOn': False, 'lockYaw': False, 'nudge': 0,
        }
        if fire:
            decorations[mid]['fire'] = fire
        editor['decoMeta'][mid] = {
            'model3d': 'prop', 'exitKind': None, 'props3d': True, 'rockStyle': False, 'thickWall': False, 'doorStyle': None, 'wallTexture': None,
            'solidHouse': False, 'solidCart': False, 'solidRock': False, 'chest': False, 'manual': True, 'art': '',
        }
        editor['decorationInfo'][mid] = {'section': SECTION, 'tile': None, 'thumb': '', 'blocksByDefault': bool(m['blocks'])}
        if mid not in editor['architectureOrder']:
            editor['architectureOrder'].append(mid)
        ids.append(mid)
    return ids


def dump_models(models):
    return json.dumps(models, ensure_ascii=False, indent=2) + '\n'


def dump_catalog(catalog):
    return json.dumps(catalog, ensure_ascii=False, separators=(',', ':'))


def save(path, text):
    """Writes over the file in place. Another program reading it at that moment makes Windows refuse to empty it first
    (Errno 22), so the new text goes over the old and the file is cut to length after; tried again for a few seconds."""
    data = text.encode('utf-8')
    for _ in range(40):
        try:
            with open(path, 'r+b') as f:
                f.write(data)
                f.truncate(len(data))
            return
        except OSError:
            time.sleep(0.5)
    raise SystemExit(f'could not write {path}')


def main():
    manifest = json.loads(MANIFEST.read_text(encoding='utf-8'))
    models = json.loads(MODELS.read_text(encoding='utf-8'))
    catalog = json.loads(CATALOG.read_text(encoding='utf-8'))
    ids = register(models, catalog, manifest)
    save(MODELS, dump_models(models).replace('\n', '\r\n'))  # this file's own line ends
    save(CATALOG, dump_catalog(catalog))
    print('registered:', ', '.join(ids))


if __name__ == '__main__':
    main()
