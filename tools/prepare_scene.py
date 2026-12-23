"""Generate local diagnostic scene assets from a USA disc image."""
import argparse
import tempfile
from pathlib import Path
from prepare_level import load_level
from ground_obj import export as export_ground
from ground_validate import validate as validate_ground
from scene_manifest import prepare_scene
from scene_instances import split_meshes
from test_export_integrity import validate

def prepare(image, destination, level):
    dest = Path(destination).resolve()
    if dest.exists():
        raise FileExistsError(f'Choose a new output directory: {dest}')
    dest.parent.mkdir(parents=True, exist_ok=True)
    pfm, tex, scene, ground = load_level(image, level, include_scene=True, include_ground=True)
    with tempfile.TemporaryDirectory(prefix='.scene-', dir=dest.parent) as tmp:
        output = Path(tmp)/'assets'
        result = prepare_scene(pfm, tex, scene, level, output)
        validate(output)
        meshes = split_meshes(output)
        with (output/'ground.obj').open('x', encoding='ascii') as out:
            export_ground(ground, out)
        with (output/'ground.obj').open(encoding='ascii') as terrain:
            validate_ground(terrain)
        if dest.exists():
            raise FileExistsError(dest)
        output.rename(dest)
    return dict(placements=result[0], available=result[1], meshes=len(meshes), terrain='ground.obj', export=result[2])

if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('image', type=Path)
    p.add_argument('destination', type=Path)
    p.add_argument('--level', type=int, default=1, choices=range(1,12))
    a = p.parse_args()
    if not __debug__:
        p.error('Run without -O to enable integrity checks')
    print(prepare(a.image, a.destination, a.level))
