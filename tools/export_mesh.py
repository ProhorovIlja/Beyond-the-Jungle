"""Export a single mesh from locally extracted PFM and TEX archives."""
import argparse
import struct
from pathlib import Path
from pfm_stride import records
from pfm_textured import export

def select_mesh(data, ident):
    matches = [m for m in records(data) if m['id'] == ident]
    if len(matches) != 1:
        raise ValueError(f'mesh {ident} not found')
    m = matches[0]
    return struct.pack('<I', 1) + data[m['offset']:m['offset']+m['size']]

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('pfm', type=Path)
    p.add_argument('tex', type=Path)
    p.add_argument('destination', type=Path)
    p.add_argument('--mesh', type=int, required=True)
    a = p.parse_args()
    stats = export(select_mesh(a.pfm.read_bytes(), a.mesh), a.tex.read_bytes(), a.destination)
    print(stats)
    return 0 if stats.get('mesh') == 1 else 1

if __name__ == '__main__':
    raise SystemExit(main())
