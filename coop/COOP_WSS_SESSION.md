# End-to-end online session qualification (v70 companion)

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
build, real internet/NAT, actual game STATE, hard reconnect/rematch and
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
