#!/usr/bin/env python3
"""Read-only conservative approach census for locally owned Level01 data.

The original resident platform and ground layout is verified in the title
hook and original loader. This estimates geometric floor/slope and exact
camera trigger selection; only the real game's native height/attribute
queries can admit a diagnostic placement. No original data is exported.
"""
import argparse
import math
import struct
from pathlib import Path
import sys

REGIONS = 36
GROUND_STRIDE = 4880
GROUND_VERTICES = 17 * 17 * 8
CAMERA_STRIDE = 516
PLATFORM_STRIDE = 964
MAX_RADIUS = 6400


def region_at(x, z):
    if not -49152 <= x < 49152 or not -49152 <= z < 49152:
        return None
    return (z // 16384 + 3) * 6 + x // 16384 + 3


def orient(p, a, b):
    return (a[0]-p[0])*(b[1]-p[1])-(a[1]-p[1])*(b[0]-p[0])


def triangle_estimate(point, vertices):
    """Conservative projected inside test and geometric Y estimate."""
    a,b,c = vertices
    aa,bb,cc = [(v[0],v[2]) for v in vertices]
    den = orient(aa,bb,cc)
    if not 512 <= abs(den) <= (2**31-1)//2:
        return None
    weights = (orient(point,bb,cc), orient(point,cc,aa), orient(point,aa,bb))
    if any(w*den < 0 for w in weights):
        return None
    u = [a[k]-b[k] for k in range(3)]
    v = [c[k]-b[k] for k in range(3)]
    nx,ny,nz = u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0]
    # Original attribute is signed normal Y; use a safety margin from -3583.
    length2 = nx*nx+ny*ny+nz*nz
    if ny >= 0 or 100*ny*ny < 81*length2:
        return None
    # Return integer rounded estimate; do not claim exact guest GTE rounding.
    y = round(sum(w*q[1] for w,q in zip(weights,vertices))/den)
    return y, round(4096*ny/math.sqrt(length2))


def ground_at(ground,x,z):
    r = region_at(x,z)
    if r is None or len(ground)!=REGIONS*GROUND_STRIDE:
        return None
    ox,oz=(r%6-3)*16384+8192,(r//6-3)*16384+8192
    tx,tz=(x&16383)//1024,(z&16383)//1024
    off=r*GROUND_STRIDE
    flag=ground[off+GROUND_VERTICES+tx*16+tz]
    ids=(tz*17+tx,tz*17+tx+1,(tz+1)*17+tx,(tz+1)*17+tx+1)
    vertices=[struct.unpack_from('<hhh',ground,off+i*8) for i in ids]
    triangles=((0,2,1),(3,1,2)) if flag&128 else ((1,0,3),(2,3,0))
    # Match the original selection order and skip any degenerate tile.
    if any(not 512<=abs(orient(*[(vertices[i][0],vertices[i][2]) for i in tri]))<=(2**31-1)//2 for tri in triangles):
        return None
    for tri in triangles:
        vs=[vertices[i] for i in tri]
        p=(x-ox,z-oz);xy=[(v[0],v[2]) for v in vs]
        den=orient(*xy)
        if all(w*den>=0 for w in (orient(p,xy[1],xy[2]),orient(p,xy[2],xy[0]),orient(p,xy[0],xy[1]))):
            estimate=triangle_estimate(p,vs)
            return (r,*estimate) if estimate else None
    return None


def camera_at(camera,x,z):
    """First exact supported in-range trigger or None for persistence."""
    r=region_at(x,z)
    if r is None or len(camera)!=REGIONS*CAMERA_STRIDE:
        raise ValueError("invalid camera region/table")
    row=camera[r*CAMERA_STRIDE:(r+1)*CAMERA_STRIDE]
    n=row[513]
    if n>32:raise ValueError("invalid camera count")
    for j in range(n):
        rad=struct.unpack_from('<i',row,j*4)[0]
        cx,cz=struct.unpack_from('<hh',row,128+j*4)
        dx,dz=(x&16383)-cx,(z&16383)-cz
        kind=row[448+j]
        if rad>0 and dx*dx+dz*dz<rad and kind<7:
            return kind
    return None


def platform_rows(platform):
    if len(platform) not in (REGIONS*PLATFORM_STRIDE,REGIONS*PLATFORM_STRIDE+8064):
        raise ValueError("invalid platform table length")
    for r in range(REGIONS):
        row=platform[r*PLATFORM_STRIDE:(r+1)*PLATFORM_STRIDE]
        n=row[960]
        if n>32:raise ValueError("invalid platform count")
        for j in range(n):
            x,y,z=struct.unpack_from('<iii',row,96+j*16)
            yield r*32+j,row[64+j],row[928+j],x,y,z


def approach_candidates(ground,camera,slot,max_radius=MAX_RADIUS,step=256):
    ident,kind,mode,x,y,z=slot
    if kind!=0 or not 1<=mode<=6:return []
    candidates=[]
    for dx in range(-max_radius,max_radius+1,step):
        for dz in range(-max_radius,max_radius+1,step):
            d2=dx*dx+dz*dz
            if d2<400**2 or d2>max_radius**2:continue
            p,q=x+dx,z+dz
            g=ground_at(ground,p,q)
            if not g or abs(g[1]-y)>2200:continue
            c=camera_at(camera,p,q)
            if c not in (None,0):continue
            # Geometric ranking only: prefer nearby safe original floor.
            candidates.append((d2,abs(g[1]-y),p,q,*g,c))
    candidates.sort(key=lambda v:(v[0],v[1],v[2],v[3]))
    return candidates


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--disc',type=Path,required=True)
    ap.add_argument('--framework-tools',type=Path,required=True)
    ap.add_argument('--limit',type=int,default=5)
    a=ap.parse_args()
    if not 1<=a.limit<=20:ap.error('--limit must be 1..20')
    sys.path.insert(0,str(a.framework_tools.resolve()))
    from aot_overlay_pipeline import Disc
    d=Disc(a.disc)
    prefix='PITFALL/LEVEL_01/GENERAL/'
    ground,camera,platform=[d.read(prefix+name) for name in ('GROUND.BIN','CAMERA.BIN','PLATFORM.BIN')]
    for slot in platform_rows(platform):
        if not slot[2]:continue
        rows=approach_candidates(ground,camera,slot)
        print(f'slot={slot[0]} mode={slot[2]} candidates={len(rows)}')
        for d2,dy,x,z,r,floor,normal,trigger in rows[:a.limit]:
            print(f'  x={x} z={z} region={r} estimated_floor={floor} normal_y={normal} trigger={trigger} distance={math.isqrt(d2)}')

if __name__=='__main__':main()
