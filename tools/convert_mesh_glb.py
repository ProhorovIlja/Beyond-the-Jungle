"""Offline diagnostic OBJ to GLB conversion; not a fidelity-certified exporter."""
import argparse
from pathlib import Path
import trimesh
import numpy as np

def convert(source, destination):
    source, destination = Path(source), Path(destination)
    if source.suffix.lower() != '.obj' or destination.suffix.lower() != '.glb':
        raise ValueError('Expected OBJ input and GLB output')
    scene = trimesh.load(source, force='scene', process=False)
    if not scene.geometry:
        raise ValueError('Empty input')
    payload = scene.export(file_type='glb')
    import io
    check = trimesh.load(io.BytesIO(payload), file_type='glb', force='scene', process=False)
    if not check.geometry or not np.allclose(scene.bounds, check.bounds, rtol=1e-6, atol=1e-6):
        raise ValueError('Roundtrip bounds mismatch')
    if sum(len(g.faces) for g in scene.geometry.values()) != sum(len(g.faces) for g in check.geometry.values()):
        raise ValueError('Roundtrip face count mismatch')
    with destination.open('xb') as f:
        f.write(payload)

if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('source', type=Path)
    p.add_argument('destination', type=Path)
    a = p.parse_args()
    convert(a.source, a.destination)
