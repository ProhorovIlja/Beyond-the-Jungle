"""One-shot local PresentMon CSV comparison and optional settings candidate.
No capture, telemetry service, network or original-file modification.
Each capture must use the same validated workload, build, machine and settings except renderer/scale.
"""
import argparse
import csv
import json
import math
from pathlib import Path
import statistics
from graphics_profile import candidate, settings

MAX_ROWS = 2_000_000
RENDERERS = {'opengl', 'vulkan', 'software'}


def percentile(values, p):
    return sorted(values)[max(0, math.ceil(len(values) * p) - 1)]


def read_capture(path, pid, swapchain, warmup=120, minimum=600):
    if type(pid) is not int or pid <= 0 or not isinstance(swapchain,str) or not swapchain:
        raise ValueError('explicit process and swapchain required')
    values=[]; seen=0; invalid=0
    with Path(path).open(encoding='utf-8-sig', newline='') as f:
        rows=csv.DictReader(f)
        required={'ProcessID','SwapChainAddress','MsBetweenPresents'}
        if not rows.fieldnames or not required.issubset(rows.fieldnames) or len(set(rows.fieldnames))!=len(rows.fieldnames):
            raise ValueError('unsupported or ambiguous CSV columns')
        for n,row in enumerate(rows,1):
            if n>MAX_ROWS:raise ValueError('capture exceeds row limit')
            if row.get('ProcessID')!=str(pid) or row.get('SwapChainAddress','').lower()!=swapchain.lower():continue
            seen+=1
            if seen<=warmup:continue
            try:
                value=float(row['MsBetweenPresents'])
                if not math.isfinite(value) or value<=0:raise ValueError()
            except (TypeError,ValueError):
                invalid+=1;continue
            values.append(value)
    if len(values)<minimum or invalid:
        raise ValueError('too few frames or invalid frame intervals after warmup')
    mean=statistics.fmean(values)
    return {'frames':len(values),'mean_fps':1000/mean,'p95_ms':percentile(values,.95),'p99_ms':percentile(values,.99), 'max_ms':max(values), 'duration_s':sum(values)/1000}


def evaluate(manifest, directory):
    if type(manifest.get('schema')) is not int or manifest['schema']!=1: raise ValueError('unknown schema')
    target=manifest.get('target_fps'); coop=manifest.get('coop')
    if type(target) not in (int,float) or not math.isfinite(target) or not 1<=target<=1000 or type(coop) is not bool:raise ValueError('invalid target')
    identity=manifest.get('workload_identity')
    if not isinstance(identity,str) or not identity.strip(): raise ValueError('workload identity required')
    configs=manifest.get('configurations')
    if not isinstance(configs,list) or not 1<=len(configs)<=64:raise ValueError('invalid configurations')
    limit=1000/target; output=[]; variants=set(); captures_seen=set()
    root=Path(directory).resolve()
    for c in configs:
        renderer=c.get('renderer'); scale=c.get('scale'); runs=c.get('runs')
        if renderer not in RENDERERS or type(scale) is not int or not 1<=scale<=32 or (renderer,scale) in variants:raise ValueError('invalid or duplicate configuration')
        variants.add((renderer,scale))
        if not isinstance(runs,list) or not 2<=len(runs)<=8:raise ValueError('two independent captures minimum')
        if any(type(c.get(k)) is not bool for k in ('visual_pass','capability_pass','coop_camera_pass','guest_speed_pass')):raise ValueError('explicit compatibility checks required')
        metrics=[]
        for run in runs:
            if not isinstance(run,dict) or run.get('workload_identity')!=identity:raise ValueError('incomparable workload')
            p=(root/run['csv']).resolve(strict=True)
            if not p.is_relative_to(root) or p in captures_seen:raise ValueError('capture outside directory or reused')
            captures_seen.add(p)
            metrics.append(read_capture(p,run['pid'],run['swapchain']))
        p95=max(m['p95_ms'] for m in metrics);p99=max(m['p99_ms'] for m in metrics)
        reasons=[]
        if not c['visual_pass']:reasons.append('visual')
        if not c['capability_pass']:reasons.append('capability')
        if not c['guest_speed_pass']:reasons.append('guest_speed')
        if coop and not c['coop_camera_pass']:reasons.append('camera')
        if p95>limit or p99>1.25*limit:reasons.append('frame_budget')
        if renderer=='software' and scale!=1:reasons.append('software_reference_only')
        output.append({'renderer':renderer,'scale':scale,'p95_ms':p95,'p99_ms':p99,'runs':metrics,'pass':not reasons,'failures':reasons})
    eligible=[c for c in output if c['pass']]
    best=min(eligible,key=lambda c:(-c['scale'],c['p99_ms'],c['p95_ms'],c['renderer'])) if eligible else None
    return {'schema':1,'target_fps':target,'workload_identity':identity,'coop':coop,'results':output,'recommendation':{'renderer':best['renderer'],'scale':best['scale']} if best else None}


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('manifest',type=Path);p.add_argument('--settings',type=Path);p.add_argument('--candidate',type=Path)
    a=p.parse_args()
    if bool(a.settings)!=bool(a.candidate):p.error('supply both --settings and --candidate or neither')
    try:
        raw=json.loads(a.manifest.read_text(encoding='utf-8-sig'))
        result=evaluate(raw,a.manifest.parent)
        if a.candidate and result['recommendation']:
            best=result['recommendation']; profile='performance'
            if best['renderer']=='software':raise ValueError('software reference: use recommendation only')
            # Candidate has no AA, post effects or dynamic scaling. The manual capture must use that exact profile.
            if raw.get('candidate_profile')!='performance':raise ValueError('candidate_profile must explicitly match performance')
            output=candidate(a.settings.read_text(encoding='utf-8'),settings(profile,best['renderer'],best['scale']))
            with a.candidate.open('x',encoding='utf-8',newline='') as f:f.write(output)
        print(json.dumps(result,indent=2,allow_nan=False))
        return 0 if result['recommendation'] else 1
    except (OSError,ValueError,TypeError,KeyError,AttributeError) as e:
        print(json.dumps({'error':str(e)}));return 2

if __name__=='__main__':raise SystemExit(main())
