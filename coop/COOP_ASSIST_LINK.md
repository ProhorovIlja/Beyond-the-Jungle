# Co-op assistance — one-shot WAN conditions for the existing native fixture

Base: v48 native-coop-integration (767dea0405aecd1c03e77ff0f7b37a6d3b53f3eb).
Companion branch / draft PR #1; no changes to native title code or Ember's branch.

## Source findings, not assumptions

- Actual v48 `coop/btj_native_ingress.c` policy is
  `.rollback_supported=0, .savestates_supported=0`. Do not force rollback or
  online savestates just because the upstream runtime supports them.
- [Exact v48 source](https://github.com/ProhorovIlja/Beyond-the-Jungle/blob/767dea0405aecd1c03e77ff0f7b37a6d3b53f3eb/coop/btj_native_ingress.c),
  profile gates; [exact v48 fixture driver](https://github.com/ProhorovIlja/Beyond-the-Jungle/blob/767dea0405aecd1c03e77ff0f7b37a6d3b53f3eb/coop/qualify_live_fixture.py)
  sets PSX_NET_MODE=delay, two LAN loopback endpoints and input delay 2.
- Framework pin 2bd04c41b43ff561c164bbf2810fd2eb58c5f570:
  [mod_netplay.h](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/include/mod_netplay.h),
  [psx_netplay.c](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/src/psx_netplay.c)
  blob 0440059c13f81eeb1d77b658157a7be9eada9a6f parses PSX_NET_BIND/PEER
  and enforces the registered profile's rollback permission.
  [NETPLAY.md](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/docs/NETPLAY.md)
  blob c1d1434b6b6be67dbca1e1901bde60f66661227c;
  [ROLLBACK_MOTK_HOOKUP.md](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/docs/ROLLBACK_MOTK_HOOKUP.md)
  blob 670a8028c4ae2b96e92479d61d547682ef77792d describes the actual rollback/snapshot path.
- Investigated standard Linux [tc-netem](https://github.com/iproute2/iproute2/blob/main/man/man8/tc-netem.8).
  Isolated user/network namespace netlink operations are denied in this
  environment. Do **not** change the host's network interfaces.
  No accessible native impairment flag was found in the pinned
  psx_netplay.c; use a test-only loopback adapter, not a second netcode.

## Implementation

Existing fixture gains optional `--link-profile wan-light|wan-shaky` and
`--link-seed INTEGER`. Default invocation remains direct/unchanged.
The adapter forwards the existing recomp-net UDP datagrams unchanged,
with a two-socket local mapping that preserves each peer's configured
source endpoint. Only 127.0.0.1 and the two expected source ports allowed.
No packet parsing, reliability implementation, external sockets, host
firewall changes, or service. Scoped helper thread joined on completion
or failure; no schedules or unattended jobs.

| Profile | Base one-way delay | Jitter | Deterministic loss |
|---|---:|---:|---:|
| wan-light | 30 ms | ±8 ms | every 37th received packet per direction |
| wan-shaky | 65 ms | ±20 ms | every 17th received packet per direction |

These are synthetic approximations, not measured WAN characteristics or
suggested production netcode defaults. The base nominal RTT is twice the
one-way delay, not actual measured network RTT. The helper is transparent
during boot; faults begin at the fixture's existing GAMEPLAY marker.
Real transmission, drops and bounded scheduled delay are counted for
both directions; zero measured application, foreign source, overflow,
invalid accounting or a failed helper cannot qualify the fixture.

The driver emits NET_FAULT_PROFILE and NET_FAULT_RESULT and the existing
receipt pipeline validates them. A requested profile with missing, duplicate,
malformed or mismatching evidence cannot qualify; the existing native actor,
pickup/checkpoint, digest and peer-exit gates remain in effect. The receipt
can also require --link-profile explicitly. Scheduled delay is not a measured
end-to-end latency; wall-time lower bounds are independently tested on real
loopback sockets.

## Reproduction / evidence

```sh
cd coop
python -m unittest -v test_live_receipt test_native_profile_gate test_fixture_link
python -m py_compile qualify_live_fixture.py qualify_live_receipt.py fixture_link.py
```

31 passing tests (27 previous plus 4); two live synthetic loopback UDP
profile subtests send 74 and 34 impaired datagrams per direction,
respectively. Both prove two expected drops per direction and exact
payload/source identity for the other datagrams; verify the helper exits
and receipt rejects non-exercised or incorrect impairment evidence.
These are real UDP socket tests using generic payloads, not actual gameplay.

For an authorized fixture run, reuse existing v48 driver invocation with
the same input paths and --native-world, add --link-profile wan-light
--link-seed 17, then explicitly require the same native and link profile
in qualify_live_receipt. Do not retry with fewer checks on failure.
A run under WAN conditions is not yet a real internet/ICE/relay qualification.
No private fixture binary or raw v48 files are available here. No actual
title boot, Windows executable, gameplay under fault conditions, rollback,
reconnect, or online shared save/load was verified. The current delay-only
policy remains unchanged; rollback and save support need proper state
serialization and deterministic restoration before opting in.
