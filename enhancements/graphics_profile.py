"""Prepare a separate PSXRecomp settings candidate; never overwrite the installation.
Requires Python 3.11+. Supported keys audited against framework pin 2bd04c41.
"""
import argparse
import json
from pathlib import Path
import re
import tomllib


def settings(profile, renderer, scale):
    if profile not in {'classic','performance','quality'} or renderer not in {'opengl','vulkan','software'} or type(scale) is not int or not 1 <= scale <= 32:
        raise ValueError('unsupported selection')
    classic = profile == 'classic'
    if renderer == 'software' and not classic:
        raise ValueError('software renderer is only offered for classic/reference')
    if classic:
        scale = 1
    return {'renderer': renderer, 'internal_resolution': f'{scale}x',
            'geometry_correction': not classic and scale >= 2,
            'perspective_texturing': not classic,
            'texture_filtering': 'nearest', 'accurate_blending': True,
            'antialiasing_mode': 'fxaa_hq' if profile == 'quality' else 'off',
            'bloom': 0.0, 'post_shader': '', 'supersample': 1.0,
            'dynamic_resolution': False, 'dithering': 'on' if classic else 'fine',
            'texture_lod': 'off', 'anisotropic_filtering': 1}


def literal(value):
    if type(value) is bool:
        return str(value).lower()
    return json.dumps(value,ensure_ascii=True)


def candidate(original, changes):
    before = tomllib.loads(original)
    if not isinstance(before.get('video',{}),dict):
        raise ValueError('video is not a table')
    lines = original.splitlines(keepends=True)
    newline = '\r\n' if '\r\n' in original else '\n'
    # Only replace plain standalone scalar assignments. Refuse ambiguous syntax.
    start = [i for i,line in enumerate(lines) if re.fullmatch(r'\s*\[video\]\s*(?:#.*)?',line.rstrip('\r\n'))]
    if len(start)>1:
        raise ValueError('ambiguous video table')
    if not start:
        if 'video' in before:
            raise ValueError('unsupported video syntax')
        if lines and not lines[-1].endswith(('\n','\r')): lines[-1]+=newline
        lines += [newline,'[video]'+newline]
        start=[len(lines)-1]
    first=start[0]+1
    end=next((i for i in range(first,len(lines)) if re.match(r'^\s*\[',lines[i])),len(lines))
    found=set()
    for i in range(first,end):
        m=re.match(r'^\s*([A-Za-z0-9_]+)\s*=',lines[i])
        if m and m[1] in changes:
            key=m[1]
            # Reject non-scalar or multiline original value; preserve inline comments.
            v=before.get('video',{}).get(key)
            if type(v) not in (str,int,float,bool): raise ValueError('unsupported setting syntax')
            if '\n' in str(v) or '\r' in str(v): raise ValueError('multiline setting')
            # Parse the line alone to guarantee it is a complete scalar assignment.
            if tomllib.loads(lines[i]).get(key)!=v: raise ValueError('nonlocal assignment')
            # Preserve comment with tokenizer aware of quoted strings.
            raw=lines[i].rstrip('\r\n'); quote=None; escaped=False; comment=''
            for k,ch in enumerate(raw):
                if escaped: escaped=False; continue
                if quote=='"' and ch=='\\': escaped=True; continue
                if quote:
                    if ch==quote: quote=None
                elif ch in ('"',"'"): quote=ch
                elif ch=='#': comment=' '+raw[k:];break
            lines[i]=key+' = '+literal(changes[key])+comment+newline
            found.add(key)
    additions=[k+' = '+literal(v)+newline for k,v in changes.items() if k not in found]
    if additions and end and not lines[end-1].endswith(('\n','\r')): lines[end-1]+=newline
    lines[end:end]=additions
    output=''.join(lines)
    expected=before.copy();expected['video']={**before.get('video',{}),**changes}
    if tomllib.loads(output)!=expected:
        raise ValueError('candidate would change unrelated configuration')
    return output


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--settings',type=Path,required=True)
    p.add_argument('--output',type=Path,required=True)
    p.add_argument('--profile',choices=['classic','performance','quality'],required=True)
    p.add_argument('--renderer',choices=['opengl','vulkan','software'],required=True)
    p.add_argument('--scale',type=int,required=True)
    p.add_argument('--vulkan-validated',action='store_true',help='Confirm you manually validated Vulkan visual compatibility')
    a=p.parse_args()
    if a.renderer=='vulkan' and not a.vulkan_validated: p.error('Vulkan needs title validation; use OpenGL until verified')
    try:
        with a.settings.open(encoding='utf-8',newline='') as f: original=f.read()
        out=candidate(original,settings(a.profile,a.renderer,a.scale))
        with a.output.open('x',encoding='utf-8',newline='') as f:f.write(out)
    except (OSError,ValueError) as e:
        p.error(f'candidate not produced: {type(e).__name__}')
    print('Candidate written. Original untouched. Review and test in a separate installation.')

if __name__=='__main__':main()
