"""Diagnostic OBJ export: Level 01 world indexing, spatial-query topology."""
from ground_archive import blocks
from ground_topology import triangles


def export(data, out):
    for b in blocks(data):
        k = b['index']
        out.write(f'o ground_{k:02d}\n')
        for x,y,z,_ in b['vertices']:
            out.write(f'v {x+(k%6)*16384-40960} {y} {z+(k//6)*16384-40960}\n')
        base = k*289+1
        for a,c,d in triangles(b['attributes']):
            out.write(f'f {base+a} {base+c} {base+d}\n')


if __name__ == '__main__':
    import argparse
    from pathlib import Path
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('archive', type=Path)
    p.add_argument('output', type=Path)
    a = p.parse_args()
    data = a.archive.read_bytes()
    if len(data) not in (36*4880,36*2568):
        p.error('unsupported terrain archive size')
    with a.output.open('x', encoding='ascii') as out:
        export(data,out)
