#!/usr/bin/env python3
"""Use the existing profile compatibility gate; online-only opt-in."""
import pathlib, re, sys
PATTERN = re.compile(rb'(\.compatibility_id\s*=\s*")(btj-native-coop-integrated-v[0-9]+-campaign-probe)(")')
SUFFIX = b'-netepoch1'
def apply(data):
    matches=list(PATTERN.finditer(data))
    if len(matches)!=1:
        raise ValueError('expected exactly one unmodified native campaign profile')
    m=matches[0]
    value=m[2]+SUFFIX
    if len(value)>=64:
        raise ValueError('online compatibility ID exceeds PSXRecomp limit')
    return data[:m.start(2)]+value+data[m.end(2):]
if __name__=='__main__':
    if len(sys.argv)!=2: raise SystemExit('usage: btj_online_identity.py GENERATED_INGRESS_C')
    path=pathlib.Path(sys.argv[1])
    path.write_bytes(apply(path.read_bytes()))
