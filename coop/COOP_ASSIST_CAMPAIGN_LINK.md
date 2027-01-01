# Native campaign recovery under impaired UDP (v68 assist, 2027-01-02)

This is the next qualification layer after Ember's v53 coordinated stock
save/load and v58–v68 original campaign integration. The previous Snapshot
schema 3 is already integrated and live recovery is demonstrated. Do not fork
a new save format, regenerate levels or insert a second transport.

The existing `qualify_native_resume.py` now supports optional
`--link-profile wan-light|wan-shaky` and `--link-seed`. It reuses the already
implemented `FixtureLink` (two loopback sockets, no protocol parsing, no
system firewall/traffic changes). Start transparent for stock peer handshake;
activate immediately before the existing host-only stock LOAD. The impairment
remains active during synchronized state transfer/hash negotiation, individual
native actor restoration, controller movement and local rendering. It is
restricted to the ordinary campaign-probe profile, with both-seat rendering
required. Placement/fixture builds and other qualification modes are refused.
No production game flags, snapshot format or network behavior are changed.

The new strict evidence gate requires:
- Actual stock save-state completion on both native peers (existing driver).
- Two matching native actor restore/move witnesses **after this LOAD barrier**,
  consecutive native rows and no uncommitted actor transactions.
- At least three matching canonical digest samples. The common sample interval
  brackets restore and movement, with no gaps or mismatches inside it.
- Both seat-specific original views and stock runtime counters showing successful
  verification, no leaks, mismatch, watchdog or abort.
- Actual impaired traffic forwarded in both directions during the load and
  post-load movement intervals, and total measured deterministic packet drops,
  jitter/latency and no link error in both directions.
- Both peer processes exit normally with zero status. No forced shutdown passes.
  A partial run still retains the isolated link evidence for diagnosis.

Profiles are the existing 30±8 ms one-way / every 37th packet drop and
65±20 ms one-way / every 17th packet drop. The scheduler uses the existing
seeded jitter and per-direction deterministic packet loss. It does not claim
that local synthetic impairment simulates every Internet/NAT behavior, and does
not simulate a full disconnect.

## Run in the real private native build environment

Use the existing normal `BTJ_BUILD_MODE=native-campaign-probe` build and an
already verified compatible coordinated checkpoint, such as the private Level04
checkpoint referenced by `coop/evidence/v68-live-level04.json`. No protected
game files or save bytes are exported. Example (replace private paths):

```sh
python coop/qualify_native_resume.py \
  --kit /private/kit --exe /private/build/pitfall_3d_beyond_the_jungle \
  --disc /private/game.cue --bios /private/bios.bin \
  --save /private/level04.pst \
  --prior-receipt coop/evidence/v68-live-level04.json \
  --campaign-probe 4 --require-campaign-render \
  --link-profile wan-light --link-seed 17 --output /private/new-light-run
```

Repeat with the same verified checkpoint, `wan-shaky`, and a fresh output
directory. Do not reuse the working installation or a previously used output.
The existing runtime negotiates content/build identity; this does not bypass
the actual game's save validation. Before any release, real WAN/ICE/TURN,
transient disconnect/rejoin and all campaign/boss routes still require their
own end-to-end testing.

## Evidence from this change

Python regression: 29/29 tests (7 new, 22 existing integrated/registry/UDP
tests); these include actual bidirectional local UDP on both impairment
profiles and two traffic-phase measurements, malformed/gapped/divergent
canonical evidence, executable fixture refusal, and both-view counter checks.
The native driver syntax and CLI checked. The actual retail native EXE and
private build toolchain are not present in this workspace, so the end-to-end
impaired campaign run is **not yet executed**. No release binary is produced.
