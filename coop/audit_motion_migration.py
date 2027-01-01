#!/usr/bin/env python3
"""Read-only narrow audit for native jump, fall, ledge and motion history.
Candidates are not installed hooks; use supplied lawful disc data only.
"""
import argparse,json,sys
from pathlib import Path
from audit_overlay_anchors import CAMPAIGN, classify, exe_words_bytes, reference_anchors

HISTORY_PCS=(0x800226bc,0x80022734,0x800227a8,0x80033c24,0x80033c54)
ACTION_NAMES=("jump_entry_sha","jump_stand_sha","fall_update_sha","land_update_sha",
              "ledge_threshold_sha","ledge_entry_sha","ledge_drift_sha","ledge_state_sha")

def audit_motion(source,disc):
    reference=exe_words_bytes(disc.read(CAMPAIGN[0][1]),CAMPAIGN[0][0])
    anchors,_=reference_anchors(source,reference)
    target={k:v for k,v in anchors.items() if v[0] in HISTORY_PCS or k in ACTION_NAMES}
    if len(target)!=13:
        raise ValueError(f"expected all 13 reviewed Level01 guards, found {len(target)}")
    output={"scope":"Static candidate inventory only; no cross-overlay native runtime qualification.",
            "reference_anchors":sorted(target),"overlays":{}}
    for name,path in CAMPAIGN:
        rows=classify(target,exe_words_bytes(disc.read(path),name))
        counts={}
        for v in rows.values():counts[v["classification"]]=counts.get(v["classification"],0)+1
        output["overlays"][name]={"counts":counts,"anchors":rows}
    return output

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--disc",type=Path,required=True)
    p.add_argument("--framework-tools",type=Path,required=True)
    p.add_argument("--source",type=Path,default=Path(__file__).with_name("btj_native_ingress.c"))
    args=p.parse_args()
    sys.path.insert(0,str(args.framework_tools.resolve()))
    from aot_overlay_pipeline import Disc
    print(json.dumps(audit_motion(args.source.read_text(),Disc(args.disc)),sort_keys=True,indent=2))

if __name__=="__main__":main()
