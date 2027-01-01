# Co-op assistance — native profile evidence and reuse handoff

Base: native-coop-integration v48, commit 767dea0405aecd1c03e77ff0f7b37a6d3b53f3eb.
Companion branch only; do not merge on behalf of the integration owner.
No title code, assets, guest memory implementation, or new netcode added.

## Why this patch matters

The same original controller, terrain, region loop, checkpoint and life
accounting must serve both players. The v48 receipt in the base branch reports
240 original actor/collision calls, 3 original pickup grants, one checkpoint
and an independent native life debit/restore; 137 matching sampled canonical
digests. The checkpoint and death stimuli were deliberately diagnostic.
That is focused native reuse evidence, not a finished production co-op mode.

Independent receipt verification was conditional on the presence of trace
strings. With **both** peer logs stripped of all native traces, a matching
terminal marker, two matching digest samples, COMPLETE and a clean driver
result produced full_pass=true for **all four** stages 60–63 on the exact
base source. This does not invalidate v48's recorded results: the existing
live driver additionally validates native traces. It is an independent
receipt integrity bug that matters when collecting/archiving large batches.

Fix:
- Native profile declaration emitted by the existing one-shot driver before
  starting the two peers. No new launcher, network stack or test runner.
- Terminal stages 60–63 require the existing parsers' matching original
  actor, pickup, batch or checkpoint evidence. Stage 62 distinguishes
  the 24-step pickup and 120-step batch, with explicit/declaration support.
  Ambiguous historical pickup logs require --native-profile pickup.
- The terminal marker payload must match between peers and its native
  grant/distinct-slot counters must agree with witnessed and committed
  events rather than merely the stage number.
- Checkpoint timer evidence must name the same checkpoint and include
  one actual grant transition 0/0 -> 1/128 with a valid order and the
  expected countdown edge if the original marker starts on timer 1.
- A claimed success with missing native evidence is refused; detailed
  failed sections remain in the receipt. No new game state is simulated
  by the verifier. Existing non-native profiles retain their behavior.

## Practical reuse path for the integration owner

Verified the **exact** PSXRecomp pin 2bd04c41b43ff561c164bbf2810fd2eb58c5f570,
not just latest master:
- [psx_netplay.h](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/include/psx_netplay.h)
  blob 1ef09012446c1ff9c7c3b4ed215ed23eaa9d7da1. The existing
  psx_netplay_sim_pad API reads canonical published seat input, including
  rollback history overrides. Reuse this rather than adding an independent
  P2 input transport. Session seats and mapped controller ports are distinct.
- [NETPLAY.md](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/docs/NETPLAY.md)
  blob c1d1434b6b6be67dbca1e1901bde60f66661227c. Existing rollback/delay,
  content/BIOS handshake, peer-local camera path, LAN/ICE lobby support.
  Current project fixture uses PSX_NET_MODE=delay, so matching v48 digests
  do not prove rollback, WAN, or drop-in/out. Reuse this transport and
  qualify rollback separately rather than adding a second network layer.
- [RENDER_PASSES.md](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/docs/RENDER_PASSES.md)
  blob dac30d42c5210c210139e37ca8561bb52f78166c. Existing native render
  sandbox restores machine/VRAM, supports local peer viewport and has
  memory store, mod-arena first-write backup and device-policy gates.
  Inspect/reuse the established transaction invariants when optimizing
  the provisional actor context bank; **do not** call the presentation
  render sandbox as a gameplay transaction (its restore is unconditional
  and rollback resimulation refuses render passes). The canonical actor
  path must still retain validated per-actor writes and route shared
  world effects once. Distinct local view != second canonical world update.

The next costly step is not recreating movement or every object: use the
same original native controller and world handlers with actor-slot
selection, explicit private personal state, one canonical shared world.
Batch by verified native handler identity rather than visual model or
numeric type alone. Test original P1 vs P2 behavior for each distinct
mechanism family, then cross-overlay signatures and representative
transitions. For instance v48 has candidates for all 11 main-level
checkpoint commit conventions, but only 8 restore candidates and
no boss coverage in that census. Do not equate static candidates with
live qualification. No claim that all overlays share one binary layout.

## One-shot reproduction and limits

From repository root:
```sh
cd coop
python -m unittest -v test_live_receipt test_native_profile_gate
python -m py_compile qualify_live_fixture.py qualify_live_receipt.py
```

Actual result here: 18 existing + 9 new tests = **27 passing**.
Positive synthetic traces cover all five declared profiles; negatives
remove necessary evidence from both peers, falsify counters, mismatch
the profile, or invalidate the checkpoint timer. Exact base negative
reproduction printed True for all four terminal stages; patched tests
reject all four.

For a real existing captured run, invoke the existing receipt CLI with
its same input paths and --native-profile world (or batch/pickup etc.).
No need to boot two processes again just to regenerate a receipt.
A new receipt requires original raw logs; this workspace has the
published JSON but not the private raw v48 logs, executable, CUE/BIOS.
No requalification of actual v48, live multiplayer, network packet
loss, Windows or gameplay performed. No background or scheduled work.
