# v69: two-player TURN route, candidate-filter correction

## Existing infrastructure, not a second netcode

The existing PSXRecomp runtime distinguishes `transport:"host"` plus
`relay_via:"ice"` (waiting-room agents; **no TURN**) from `transport:"ice"`
(two-peer ICE, obtains TURN credentials from the lobby or explicit environment
overrides). See the exact PSXRecomp revision linked below. The inspected
upstream server revision has an existing `start_transport` two-person
fallback when the host proof fails, with no gallery; its launch announces
`transport:"ice"`. No third-party lobby source is changed or deployed.
Do not assume the newer server offers a UDP SFU: the server's environment
documentation explicitly says it was retired. The earlier title integration
retains legacy SFU parsing for compatible servers, not a guarantee of
availability.

The real pinned recomp-net candidate filter had a reproducible defect:
when scanning an SDP containing host, srflx, then relay candidate lines,
the earlier non-relay line matched the later line's " typ relay" substring.
It also accepted malformed type prefixes. The small patch scopes the
comparison to the current line and exact type token. Filtering failure no
longer falls through to the unfiltered SDP. The title recovery builder
applies the patch only for explicit online mode, after verifying the
recomp-net pin; the LAN profile remains unchanged.

This is **not** a privacy guarantee that libjuice will never discover a
peer-reflexive/direct candidate. In an unrestricted same-address localhost
experiment a forced relay initially selected relay candidates, then switched
to a direct peer-reflexive path. A separate issue for the upstream engine
is strict relay-only packet enforcement, if required for a release policy.
The patched SDP filter corrects the actual signaling bug, not all local
candidate selection inside libjuice.

## Actual tests

The pinned stock recomp-net and libjuice sources were previously retrieved
and every Git blob was verified. Recompiled their actual C sources as
static libraries using GCC 14.2.0. libjuice's existing TURN server is
enabled **only** in the ROM-free test build; the shipping title still
uses the upstream client-only configuration.

1. Compile test including the unmodified upstream ICE implementation:
   5 of 14 checks fail (expected baseline regression).
2. Compile against the patched implementation: all 14 pass.
3. Link the patched real recomp-net + real libjuice, create two real session
   peers. Three cases: normal direct, forced TURN, normal ICE selecting a
   TURN path when direct client traffic is denied. Each case admits 80
   input frames, transfers an exact 262144-byte synthetic STATE SAVE buffer
   host→guest using the stock chunk/ACK path, then reaches 160 admitted
   frames. Independent per-seat inputs and both peers' digests match;
   no input desync. The same digest was observed on all three paths.
4. In the relayed cases the test's link-time sendto filter denies client
   packets between distinct loopback aliases (.2/.3); the real TURN server
   listens only on .1. A direct UDP probe verifies the filter before every
   relay run. All permitted packets use real OS UDP sockets; no packet
   contents are synthesized by the filter. Normal ICE can report a
   relay allocation as prflx, so the test also checks the actual selected
   addresses and network boundary. Automatic fallback *restart timer*
   was not necessarily triggered: the automatic case proved relay selection
   with the direct route blocked, not a forced restart.
5. The reusable build function was executed on the verified reconstructed
   source trees. CLI additionally requires clean exact Git checkouts;
   that outer guard was not exercised end-to-end in this workspace.

Run on Linux (new output directory outside both clean pinned checkouts):

```bash
python3 coop/qualify_turn_transport.py /private/recomp-net /private/libjuice /private/new-turn-test
```

No scheduled checks/services, no public endpoint, no retail game data.
The test logs stay local and contain SDP; do not share raw production logs.

## Release blockers

- The pinned PSXRecomp client rejects `wss://` (TLS not implemented there).
  Do **not** expose an unsecured public lobby or send credentials across
  an untrusted cleartext WebSocket. A secure signaling integration is still
  necessary for a public release.
- The upstream server was inspected, not built or run here (Rust toolchain
  unavailable). Its fallback launch compatibility is source-reviewed,
  not verified against a live server; actual NAT, TURN credentials via a
  lobby, Windows build, two native title processes and campaign progression
  still require qualification.
- Real TURN server is libjuice's built-in local server for testing, not
  production coturn; the payload is a synthetic STATE buffer, not an
  actual original game save.
- No changes to Ember's branch; this extends the existing draft PR #5.

## Pinned sources

- [PSX runtime lobby](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/src/psx_lobby_client.c)
- [PSX runtime transport and TURN](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/src/psx_netplay.c)
- [recomp-net ICE implementation](https://github.com/RetroPortingToolKit/recomp-net/blob/7a4d330ecf995b881d167234da3c0b01675fd512/src/ice/rnet_ice_agent.c)
- [upstream server fallback](https://github.com/RetroPortingToolKit/recomp-net-server/blob/a39d1d448df914602fb00078fb62ce6a42eb0f4f/src/ws_lobby.rs)
- [upstream server configuration](https://github.com/RetroPortingToolKit/recomp-net-server/blob/a39d1d448df914602fb00078fb62ce6a42eb0f4f/.env.example)
- [libjuice 1.7.2 server API](https://github.com/paullouisageneau/libjuice/blob/3c40a3545b6b1b62c7adee7f8f2bd58aa290afd6/include/juice/juice.h)
