# End-to-end online session qualification (v70–v72 companion)

## Actual defect and solution

The pinned PSXRecomp runtime uses the same legacy RNetSignal types for its
throwaway waiting-room ICE RTT probe and for the match's fresh ICE agent.
The first two-process WSS→ICE test failed after LAUNCH: the stock agent
logged mismatched STUN username fragments and did not admit its first 80
ticks. Old probe ICE credentials had entered the new match session.

The existing recomp-net-server preserves signal type, integer flag and
text and stamps the sender; no server changes are needed. The online-only
patch marks room RTT messages with flag bit 0x100 (the low byte remains
the original RNetSignal flag). Match ICE text carries a small
`BTJ1<8 hexadecimal digits>:` prefix with the server's existing session_id.
The prefix is removed before handing the original SDP/candidate to the
unchanged recomp-net engine. Old RTT after LAUNCH is discarded; match
signals with a different epoch are not admitted. A bounded early match
queue preserves a host offer that arrives before the guest's LAUNCH and
releases only the exact epoch after the stock launch handler accepts it.
WSS signal queue overflow fails closed; the early queue overflow refuses
launch rather than silently proceeding. The stock host-ICE-hub protocol
uses its own types and is not changed.

Both players require the updated online profile. The existing title
compatibility ID is extended with -netepoch1 only in the generated online
campaign-probe source. Its existing lobby version and content/session
identity machinery reject mixed builds. Offline/LAN and other profiles
stay unchanged. The prior experimental online save/profile identity may
not be accepted by the new online build; no save conversion was attempted.

## Test result

GCC, actual pinned PSXRecomp C lobby client and host-time/BIOS modules,
actual patched recomp-net and libjuice archives, libcurl TLS. Two independent
processes run the stock create, join, ready, start, launch and signal APIs,
then actual recomp-net sessions with independent synthetic input. A local
Python protocol fixture (not the Rust production service) forwards the
existing JSON; a separate process uses the real libjuice TURN server.
Host/guest receive local TURN credentials via genuine WSS. The fixture
delays guest LAUNCH until the host's first game SDP, delivers a stale epoch
copy first, then the real early SDP, and replays real queued RTT probe
traffic after launch. No game code or assets are simulated or reproduced.

All three paths passed (see evidence/wss-session-qualification.log):

| Route | Both admitted ticks | STATE payload | Canonical digest |
|---|---:|---:|---|
| Direct ICE | 160 | 262144 bytes exact | b828dbff |
| Forced TURN | 160 | 262144 bytes exact | b828dbff |
| Auto ICE, direct peer UDP denied | 160 | 262144 bytes exact | b828dbff |

The network boundary is a test-only sendto wrapper, not a shipping
firewall or packet synthesizer. Traffic to the real TURN server is counted;
auto mode actually blocked direct peer packets. Forced mode selected relays
without needing a direct drop. Each peer first admits 80 ticks, both
complete STATE SAVE, then both admit another 80; the guest checks every
byte and both input digests match. All runs preserved the delayed first
match SDP and rejected stale probe/epoch packets sufficiently to reach the
same verified result. The baseline failure is recorded in
evidence/wss-phase-baseline.txt.

The isolated host-probe interface enumeration can log EPERM in this
sandbox, and libjuice sometimes logs a redundant candidate after end-of-
gathering; the actual explicitly bound game agents complete. Existing WSS
5/5 + two native-client regressions, shell profile 7/7 and online identity
5/5 pass. Phase patch applies to the previously verified WSS source.
The real v70 generated profile declarations were checked; the online-only
identity transform changes exactly the campaign-probe declaration.

Reproduction with clean pinned runtime checkout and previously verified
static library archives, including test-only libjuice server:

```bash
bash coop/qualify_wss_native.sh PINNED_PSXRECOMP PINNED_NET_INCLUDE ICE_ARCHIVE JUICE_ARCHIVE JUICE_INCLUDE JUICE_SERVER_ARCHIVE
```

Without the two server arguments this runs the prior WSS qualification
only. No scheduled tasks, no public server or network service deployed.
The exact Rust server was reviewed at a39d1d448df914602fb00078fb62ce6a42eb0f4f:
its existing int flag, signal relay and ICE fallback fit the client changes.
It was not built here (Rust/CMake/Ninja unavailable); the fixture is not
proof of production service behavior. Full native title/CMake/Windows
build, real internet/NAT, actual game STATE, hard reconnect and
production TLS/TURN deployment remain unqualified. No playable build.

## v70 integration

The online draft branch integrates Ember's v70 commit
4507f68b808d79af3f27b6e7c134952aed1ed09f. Three-way merged the build script
against v69 and v70, retaining its new Gladiator contact/target/phase
headers and boss-valve fixture path; all other v70 original files remain
from the actual v70 tree. No modifications or commits to Ember's branch.

References:
- https://github.com/RetroPortingToolKit/recomp-net-server/blob/a39d1d448df914602fb00078fb62ce6a42eb0f4f/src/ws_lobby.rs
- https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/src/psx_netplay.c
- https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/src/mod_netplay.c

## v71: two sequential sessions in one room

The stock server already allocates a strictly increasing session ID and
clears all seats' ready bits when a launch commits. The previous section
describes netepoch1. The updated online profile is **netepoch2** (offline
unchanged), and includes:

- Native client: reject host start before both seated players confirm,
  reject consecutive in-flight start, disallow re-ready during active match,
  clear local readiness and queued signals when returning to waiting room.
- Native client: require matching room ID and a fresh monotonically
  increasing LAUNCH session ID; discard stale/duplicate launches and old
  match signals, including between matches. A stale lobby update cannot
  change an active session's ID.
- Optional upstream server patch (required for server-enforced readiness):
  only matching BTJ netepoch2 profiles require two ready seated players, no
  spectators, host authorization, checked at both prepare and commit;
  a concurrent launch with a changed previous session ID is refused.
  Other titles keep their upstream behavior. The verified source blob
  is 64fbadfc8102148c810d62a34ab2e856ea5be881. The Rust patch applies cleanly
  and includes an upstream-style unit test; Rust toolchain is unavailable
  here, so no claim of Rust build/test or service deployment.
  To apply and run the test on a clean pinned checkout, explicitly run
  `bash coop/prepare_online_lobby.sh PINNED_RECOMP_NET_SERVER_CHECKOUT`.

Expanded actual two-process chain test: each of the 3 routes launches
twice over the same original WSS connections without recreating/rejoining
the room. Both peers admit 160 ticks per match and verify the full
262144-byte synthetic state (SAVE then LOAD); each sends and receives
BYE before returning. Fixture clears ready as upstream does and replays
previous LAUNCH, old SDP and delayed RTT. 6 matches total, 12 peer runs,
same input digest b828dbff in every run. Direct peer UDP blocking and
actual TURN traffic proven in automatic fallback; WSS 5/5 + two
native-client regressions and profile mode 7/7, identity 5/5.
Evidence: `evidence/wss-rematch-qualification.log`,
`evidence/wss-rematch-regression.log`.

The actual native game menu soft-return and boss/results flow still need
end-to-end testing against the production Rust server, as do WAN,
disconnect/rejoin during a level, and the Windows title build. SAVE/LOAD
here uses synthetic bytes, not a game save. This is not a downloadable
game or a production service. No background jobs.

Base Ember v71 e668cad4117dd5e8e1e2f9f4ede2ce1e61f3b3e0; no builder
changes between v70 and v71 in Ember's tree. All original v71 changes
are retained. The companion branch changes only the online layer and
build integration.

## v72: abrupt guest loss, fresh guest seat and stock LOAD barriers

Merged Ember's actual v72 commit 541cd90d73f54bc70d3bb1044aa019a2aaec6110
using the original v71 builder as the common ancestor. V72's new independent
rollback qualification profile is preserved; the online gate still permits
only non-fixture native-campaign-probe until actual WAN rollback is
qualified. The upstream v72 evidence documents native stock rollback mode
with delayed/lossy LAN traffic, but no observed resimulation;
do not infer rollback is qualified for internet play.

The stock server already removes a disconnected guest and retains the host
room; on a fresh join it clears both ready bits. The stock PSX runtime
pumps recomp-net, detects running peer loss, soft-exits to lobby, and
prepares rematch via set_ready(0), clear_launch_pending, clear_signals,
set_ice_signal_accept(0), resume_waiting_room_rtt. The stock save/load
API is host-authoritative. No separate game networking implementation
was introduced. See pinned main.cpp lines 4686, 8252, 18278 and
psx_netplay.c lines 1995–2098.

A new guest previously reset last_launch_sid to zero even when its
JOINED response identified a previous match. A replayed previous LAUNCH
could therefore be accepted by the fresh guest. Fix: initialize the
existing monotonic launch floor with the server room session_id on both
CREATED and JOINED; reject obsolete or wrong-room lobby updates, and
pre-seat updates. Upstream allocates a fresh session_id for every start.
No wire-format change. Since Ember v72 also changes deterministic title
code while retaining its campaign-probe declaration, the online-only
generated ID now uses netepoch3 to prevent mixed v71/v72 peers; previous
online saves may be incompatible. The scoped server ready patch recognizes
both netepoch2 and netepoch3; applies cleanly, Rust test remains unrun.

The expanded one-shot harness reuses the same C client and existing
WSS/ICE/STATE APIs. In addition to three regular two-round cases, three
loss cases intentionally exit a real guest process with _exit(42)
(no BYE or graceful socket close). Host detects silence using stock
rnet_session_peer_disconnected, and can admit only the two/three
already-buffered delayed-input ticks, then stalls. A replacement process
gets a distinct server player ID and joins the same room, with stale LAUNCH,
wrong-room update and prior-session update injected. Both ready again;
new epoch launches. The host writes the exact 262144-byte synthetic SAVE
blob to a temporary file, rereads it for LOAD after rejoin, and the fresh
guest checks every byte. Existing zero-size SAVE frame coordination
probe prevents STATE_BEGIN from stalling a peer before the agreed frame.
After LOAD, the stock ready probe, hard_resync and prime_delay_inputs
are exercised before another 160 matched ticks. No game save was created
or applied; the payload is a synthetic test checkpoint.

The before-barrier log retains a failure where a faster host initiated
STATE before the guest reached tick 80. The local TURN fixture now
isolates each test case and provides sufficient finite allocations for
waiting-room probes, two sessions and the dead guest (not a production
quota change). First turn allocation-limit failure was a fixture
artifact. Local interface warning remains nonfatal.

Evidence: wss-hard-rejoin-qualification.log (6/6 scenarios, 12 sessions,
24 peer match runs, identical digest b828dbff; 3 abrupt loss/rejoin
cases), wss-hard-rejoin-baseline.log (prior client failure),
wss-hard-rejoin-before-barrier.log (test race),
wss-hard-rejoin-regression.log (WSS 5/5 + two pinned clients).
This proves fresh-session recovery of a synthetic checkpoint, not
seamless mid-level drop-in, authentication of the same person, host
migration, automatic title checkpoint load, actual native campaign
or public WAN. Existing Rust server not built/deployed. No new game
binary.

References:
- https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/src/main.cpp
- https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/src/psx_netplay.c
- https://github.com/RetroPortingToolKit/recomp-net-server/blob/a39d1d448df914602fb00078fb62ce6a42eb0f4f/src/ws_lobby.rs

Independent repeat of the final harness (wss-hard-rejoin-repeat.log)
also passed all six cases. Combined final runs: 12 scenarios, 24
sessions, 48 peer match runs; 6 abrupt loss/rejoin cases. The negative
baseline now explicitly shows the fresh guest's old LAUNCH accepted
before Ready, and the assertion fails. The final patch chain was applied
and compared byte-for-byte; mode tests 7/7 and identity tests 5/5.

## v73: actual network exercised with checkpoint policy

Ember v73 already merged the v71 online build and qualified original
Craters start. The companion merge retains v73 source, imports fresh-seat
launch protection, and updates the online identity to netepoch5.
The production checkpoint header now drives the actual WSS/ICE fixture
SAVE coordinator and recovery LOAD hash probe. In three hard guest
loss cases the host starts a second SAVE to the alternate slot, simulates
a partial serialized write, then restores the previous confirmed state to
the new guest. All 6 scenarios passed, 24 peer runs, digest b828dbff.
Native stock machine serialization/apply and real public WAN are not
covered by this fixture. See COOP_CHECKPOINT_RECOVERY.md.
