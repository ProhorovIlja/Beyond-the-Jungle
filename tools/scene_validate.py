"""Check manifest-to-mesh references and terrain structure."""
import json
from pathlib import Path
from ground_validate import validate as validate_ground

def validate_scene(directory):
    p = Path(directory)
    m = json.loads((p/'scene.json').read_text())
    if m['version'] != 1 or not 1 <= m['level'] <= 11:
        raise ValueError('invalid manifest header')
    ids = {int(f.stem.removeprefix('mesh_')) for f in (p/'meshes').glob('mesh_*.obj')}
    seen = set()
    available = 0
    for obj in m['placements']:
        key = obj['group'], obj['slot']
        if key in seen or not (0 <= key[0] < 36 and 0 <= key[1] < 32):
            raise ValueError('invalid object slot')
        seen.add(key)
        present = obj['mesh'] in ids
        if obj['geometry_available'] is not present:
            raise ValueError('geometry availability mismatch')
        available += present
    with (p/'ground.obj').open(encoding='ascii') as f:
        vertices, faces = validate_ground(f)
    return dict(placements=len(seen), available=available, meshes=len(ids), terrain_vertices=vertices, terrain_faces=faces)
