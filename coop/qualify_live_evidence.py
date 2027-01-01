"""Strict comparison of actual native two-peer fixture logs.

Never interpret a shared subset alone as proof that the whole tested
interval matched. Preserve conflicting duplicate samples, require the
same sampled ticks inside the common interval, and bracket all stages.
This validates sampled evidence, not unsampled frames or gameplay itself.
"""
import re

DIGEST = re.compile(r"rb live dig local sim=(\d+) (.+)")
DIGEST_FIELDS = ("core", "cpu", "clk", "tim", "ram", "dirty", "mod", "av",
                 "cd", "spu", "mdec", "aux")
DIGEST_PAYLOAD = re.compile(" ".join(field + r"=[0-9a-f]{8}" for field in DIGEST_FIELDS))
STAGE = re.compile(r"BTJ_FIXTURE_PASS stage=(\d+) tick=(\d+)(?: |$)")


def digest_rows(log):
    rows = {}
    for line in log.splitlines():
        if "rb live dig local sim=" not in line:
            continue
        match = DIGEST.search(line)
        if match is None:
            raise ValueError("malformed canonical digest sample")
        tick, payload = int(match[1]), match[2].strip()
        if DIGEST_PAYLOAD.fullmatch(payload) is None:
            raise ValueError(f"invalid or truncated canonical digest at tick {tick}")
        if tick in rows and rows[tick] != payload:
            raise ValueError(f"conflicting duplicate canonical digest at tick {tick}")
        rows[tick] = payload
    if not rows:
        raise ValueError("no canonical digest samples")
    return rows


def verify_digest_interval(logs, events):
    if len(logs) != 2 or not events:
        raise ValueError("exactly two logs and at least one completed stage required")
    ticks = []
    for line in events:
        match = STAGE.search(line)
        if match is None:
            raise ValueError("fixture stage without canonical tick")
        ticks.append(int(match[2]))
    if ticks != sorted(ticks):
        raise ValueError("non-monotonic fixture stage ticks")
    a, b = map(digest_rows, logs)
    # Permit differing launch/shutdown tails, not gaps in an overlapping run.
    start, stop = max(min(a), min(b)), min(max(a), max(b))
    if start > ticks[0] or stop < ticks[-1] or start >= stop:
        raise ValueError("canonical samples do not bracket the tested fixture stages")
    aa = {t for t in a if start <= t <= stop}
    bb = {t for t in b if start <= t <= stop}
    if aa != bb:
        raise ValueError(f"missing peer digest samples in common interval: "
                         f"peer0={sorted(bb-aa)}, peer1={sorted(aa-bb)}")
    for t in sorted(aa):
        if a[t] != b[t]:
            raise ValueError(f"canonical digest mismatch at tick {t}")
    return len(aa), start, stop


def verify_local_view_stats(stats, expected):
    """Qualify completed transactions, not the instantaneous GPU status.

    BUSY (6) also means an ordinary canonical DMA/exception is active;
    it does not imply a failed local view once the fixed cap is complete.
    Exact attempt, success and restore counts are the actual completion gate.
    """
    if len(stats) != 2 or expected <= 0:
        raise ValueError("exactly two peer stats and a positive fixed cap required")
    checks = ("verify_mismatch", "vram_leaks", "watchdog", "aborted", "nesting_repairs")
    fields = ("local_attempts", "local_views", "verify_checks")
    if any(stats[0][k] != 0 for k in fields) or any(stats[1][k] != expected for k in fields):
        raise ValueError("local view runtime completion counts failed")
    if any(peer[k] != 0 for peer in stats for k in checks):
        raise ValueError("local view runtime integrity failed")
    return expected
