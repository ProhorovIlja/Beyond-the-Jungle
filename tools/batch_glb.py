import argparse, hashlib, json, tempfile, re, io
from pathlib import Path
import numpy as np
import trimesh

def convert_batch(source, destination):
    source, destination = Path(source), Path(destination)
    if destination.exists(): raise FileExistsError(destination)
    files = sorted(source.glob('mesh_*.obj'))
    if not files: raise ValueError('No split mesh files')
    destination.parent.mkdir(parents=True, exist_ok=True)
    rows = []
    with tempfile.TemporaryDirectory(dir=destination.parent) as tmp:
        out = Path(tmp)/'assets'; out.mkdir()
        for path in files:
            if not re.fullmatch(r'mesh_[0-9]+', path.stem): raise ValueError(path.name)
            scene = trimesh.load(path, force='scene', process=False)
            if not scene.geometry: raise ValueError(path.name)
            blob = scene.export(file_type='glb')
            check = trimesh.load(io.BytesIO(blob), file_type='glb', force='scene', process=False)
            faces = sum(len(g.faces) for g in scene.geometry.values())
            if faces != sum(len(g.faces) for g in check.geometry.values()) or not np.allclose(scene.bounds, check.bounds, rtol=1e-6, atol=1e-6): raise ValueError('Roundtrip mismatch: '+path.name)
            name = path.stem+'.glb'; (out/name).write_bytes(blob)
            rows.append(dict(id=int(path.stem[5:]), file=name, faces=faces, sha256=hashlib.sha256(blob).hexdigest()))
        if len({r['id'] for r in rows}) != len(rows): raise ValueError('Duplicate IDs')
        (out/'manifest.json').write_text(json.dumps(dict(version=1, coordinate_convention='raw_unverified', assets=rows),indent=2)+'\n')
        if destination.exists(): raise FileExistsError(destination)
        out.rename(destination)
    return rows

if __name__ == '__main__':
    p=argparse.ArgumentParser(); p.add_argument('source'); p.add_argument('destination'); a=p.parse_args(); print(convert_batch(a.source,a.destination))
