# Integrated native qualification and save-state handoff (PR #2)

Adopted into v50 with the v50 profile ID, idle attack and optional extended normal-input world route. Native effect witnesses are reported separately. Snapshot/rollback work continues in PR #3; no capability flag is enabled.

Base: Beyond-the-Jungle commit `5cd18380c8981330007603e4c0ccf3179e7a1f42`.
Integrated current branch revision `43851b224ae0b78a55ae7ae3953935ce1f69acc7` preserves Ember’s additional native displacement/respawn witness gate.
This patch does not change the actor, world logic, networking protocol, retail
assets or profile capability flags. It uses the actual integrated driver (not
the staged placement fixture). The fault link is identical to the one proposed
in PR #1 and can be merged without introducing a second transport.

## Use

Run the existing integrated build with its normal private kit, disc and BIOS.
The driver stores its own driver.log, both peer logs, counters and receipt.
Use a new output directory for each run. Example (after local compile):

```sh
python coop/qualify_integrated_session.py --kit /path/to/kit --exe /path/to/exe \\
  --disc /path/to/disc.cue --bios /path/to/bios --output /path/to/new-run
# Repeat using --link-profile wan-light and --link-profile wan-shaky
# (optional --link-seed 17 for deterministic jitter/drop scheduling).
cd coop && python -m unittest -v test_integrated_evidence
```

Profiles apply one-way scheduled latency/jitter/drop after the native gameplay
marker: light 30 +/- 8 ms, every 37th packet; shaky 65 +/- 20 ms, every 17th.
Only the two private loopback endpoints are used; no firewall, network system
settings, external traffic or persistent service. The helper is stopped and
joined before evidence is read, and is closed on failure too. This is a
controlled impairment test, not a claim about real internet RTT or NAT.

The gate requires matching actual native step rows AND integrated rows, their
cross-reference by step/tick/held/X/Z/HP, positive original execution cycles,
original controls, independent simultaneous movement, a committed pickup,
P2-initiated pause/unpause, both clean peer exits, complete ordered route
without same-frame input collapse, clean view counters in addition to local
view trace, and canonical digest samples spanning witnessed events. The
counter sample can precede later view log rows during clean shutdown; it is
bounded by pre-query and final counts. Canonical coverage is sampled, not
every frame; this test does not qualify every level or enemy. Fault profile
success requires measured traffic and loss in both directions. No game
execution or integrated proof was available in this scratch environment.
13 parser/UDP tests passed; the integrated game run remains outstanding.

## Existing snapshot mechanism (do not duplicate)

Pinned runtime: [PSXRecomp 2bd04c41](https://github.com/RetroPortingToolKit/psxrecomp/tree/2bd04c41b43ff561c164bbf2810fd2eb58c5f570).
Reviewed exact files:
- [mod_snapshot.h](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/include/mod_snapshot.h): versioned provider; validated little-endian wire; readiness callback; forced executable profile uses plugin ID.
- [mod_snapshot.c](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/src/mod_snapshot.c): active provider set and layout cookie.
- [boot_state.c](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/src/boot_state.c): existing serializer writes BS_SEC_RAM, BS_SEC_MODMEM, BS_SEC_MOD_HOST and device state; validates host provider before restore and reads after device state.
- [savestate.c](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/src/savestate.c) and [mod_plugins.h](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/include/mod_plugins.h): existing post-load hook to rebuild derived resources.

Current ingress profile ID `btj.coop.ingress` registers a reset hook and
state digest, but no snapshot provider; both capability flags are zero.
Digest detects differences; it cannot restore them. The guest allocator
snapshot section already exists. Verify coverage of each private allocation,
including GPU DMA memory, before adding duplicate bytes.

Minimum mutable-host inventory from ingress.c:
- guest addresses: private_storage, private_table, private_heap, private_end,
  gpu_storage; validate range, alignment, relationships and arena ownership.
- generation, ctor_tick, ctor_attempted, pose_attempted, ctor_failed;
  draw_tick and gpu_used array. Encode explicit widths; do not dump a C struct.
- Audit the other included world/actor hook headers for mutable static state
  before declaring complete; this table is the starting inventory, not proof.
- enemy_view_cache is presentation-derived; reset/rebuild it after load.
- native_projection_probe_active denotes an in-flight projected guest context.
  A provider readiness guard must reject a live nonresumable host stack and
  local-view transaction; must not reject simply because the game is paused.
- Do not use the stateless snapshot guard for mutable host state.

Implement provider registration once with plugin ID, versioned schema,
write/validate/read/ready, and infallible read after prevalidation. Test a
malformed payload without state mutation, save and reload after normal gameplay,
restore and replay the same inputs, distinct HP/lives and shared committed
pickups, pause, level transitions, local-view integrity, both peer digests.
Test with a clean restart and a reconnect before promising shared save support.
Keep flags off until the actual tests pass. No new save format or parallel
rollback engine is needed. This patch records the handoff; it does not yet
implement the provider or enable save/rollback.
