"""Combine locally extracted scene data with textured geometry."""
import argparse
import json
from pathlib import Path
from scene_objects import objects
from pfm_textured import export

def prepare_scene(pfm, tex, scene, level, destination):
    placements = list(objects(scene))
    dest = Path(destination)
    stats = export(pfm, tex, dest)
    with (dest/'mesh.obj').open() as f:
        available = {int(line.strip().removeprefix('o mesh_')) for line in f if line.startswith('o mesh_')}
    for p in placements:
        p['geometry_available'] = p['mesh'] in available
    manifest = dict(version=1, level=level, coordinate_convention='raw_unverified', geometry='mesh.obj', placements=placements)
    (dest/'scene.json').write_text(json.dumps(manifest, indent=2)+'\n')
    return len(placements),sum(p['geometry_available'] for p in placements),stats

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('pfm','tex','scene','destination'):
        p.add_argument(name,type=Path)
    p.add_argument('--level',type=int,required=True,choices=range(1,12))
    a=p.parse_args()
    print(prepare_scene(a.pfm.read_bytes(),a.tex.read_bytes(),a.scene.read_bytes(),a.level,a.destination))
