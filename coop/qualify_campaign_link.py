"""One-shot evidence gates for real campaign resume over the existing fault link."""
import re
from qualify_live_evidence import digest_rows
from fixture_link import verify_link_result,PROFILES

PROFILE=re.compile(rb"btj-native-coop-integrated-v[0-9]+-[a-z0-9-]+\x00")
NORMAL=re.compile(rb"btj-native-coop-integrated-v[0-9]+-campaign-probe\x00")
LOAD_BARRIER="peer ready, resuming lockstep"

class CampaignEvidenceError(AssertionError):
    """A definitive contradiction, not a transient debug polling timeout."""

def campaign_profile(data):
    ids=set(PROFILE.findall(data))
    if len(ids)!=1 or not NORMAL.fullmatch(next(iter(ids))):
        raise CampaignEvidenceError("fault test requires a single non-fixture campaign-probe executable")
    return next(iter(ids))[:-1].decode("ascii")

def strict_resume_interval(logs,restore_tick,moved_tick):
    """None means wait for enough samples; conflicting evidence is fatal."""
    if len(logs)!=2 or not 0<=restore_tick<moved_tick:
        raise CampaignEvidenceError("invalid post-load witness interval")
    if any(LOAD_BARRIER not in t for t in logs):return None
    post=[t.rsplit(LOAD_BARRIER,1)[-1] for t in logs]
    # The peers are still writing logs. Do not treat an unfinished final
    # line as a bad digest; it will be tested once its newline arrives.
    post=[t if t.endswith("\n") else t.rpartition("\n")[0] for t in post]
    if any("rb live dig local sim=" not in t for t in post):return None
    try:a,b=map(digest_rows,post)
    except ValueError as e:raise CampaignEvidenceError(str(e)) from e
    common=set(a)&set(b)
    if any(a[t]!=b[t] for t in common):
        raise CampaignEvidenceError("conflicting canonical digest after restore")
    lo,hi=max(min(a),min(b)),min(max(a),max(b))
    aa={t for t in a if lo<=t<=hi};bb={t for t in b if lo<=t<=hi}
    # A peer's later terminal sample may still be in the transport queue.
    # A hole inside already-observed shared bounds cannot be a trailing edge.
    if aa!=bb:raise CampaignEvidenceError("missing canonical digest inside shared interval")
    if len(aa)<3 or lo>restore_tick or hi<moved_tick:return None
    return post,sorted(aa)

def verify_phases(result,profile,at_load,after_move):
    """Prove both LOAD and post-LOAD movement traffic actually crossed the proxy."""
    if not verify_link_result(result,profile):return False
    if not all(isinstance(x,list) and len(x)==2 for x in (at_load,after_move)):return False
    fields=("impaired_received","impaired_forwarded","dropped")
    for first,later,final in zip(at_load,after_move,result["directions"]):
        if not isinstance(first,dict) or not isinstance(later,dict):return False
        for field in fields:
            a,b,c=first.get(field),later.get(field),final[field]
            if type(a)!=int or type(b)!=int or not 0<=a<=b<=c:return False
        for stage in (first,later):
            if (stage["impaired_received"]<stage["impaired_forwarded"]+stage["dropped"] or
                stage["dropped"]!=stage["impaired_received"]//PROFILES[profile][2]):return False
        if not (first["impaired_received"]>0 and first["impaired_forwarded"]>0 and
                later["impaired_received"]>first["impaired_received"] and
                later["impaired_forwarded"]>first["impaired_forwarded"]):return False
    return True

def verify_campaign_view_counters(stats,rows):
    """Both local views use stock runtime accounting, not just title logs."""
    if len(stats)!=2 or len(rows)!=2:return False
    for st,frames in zip(stats,rows):
        if not isinstance(st,dict) or len(frames)<6:return False
        counts=[st.get(k) for k in ("local_attempts","local_views","verify_checks")]
        if any(type(n)!=int for n in counts) or len(set(counts))!=1 or counts[0]<len(frames):return False
        if any(type(st.get(k))!=int or st[k]!=0 for k in
               ("verify_mismatch","vram_leaks","watchdog","aborted","nesting_repairs")):return False
    return True
