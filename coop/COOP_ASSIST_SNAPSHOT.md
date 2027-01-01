# Native co-op snapshot provider, experimental schema 3 (v50d)

This extends Ember's integrated native ingress instead of replacing its actor,
renderer or netplay engine. Normal v50d builds remain unchanged. The
opt-in compiler definition `BTJ_COOP_EXPERIMENTAL_SNAPSHOT_PROVIDER` requires
`BTJ_COOP_NATIVE_INTEGRATED` and rejects fixture builds. It registers the
existing PSXModSnapshotProvider under `btj.coop.ingress` and uses a distinct
compatibility ID `btj-native-coop-integrated-v50d-snapshot-probe-v3`.
Both rollback_supported and savestates_supported remain zero in this
development build. Do not distribute as a save-enabled co-op build.
Schema 3 is intentionally incompatible with earlier experimental profiles; no save capabilities are advertised.

## Runtime reuse and fixed session layout

Pinned [PSXRecomp 2bd04c41](https://github.com/RetroPortingToolKit/psxrecomp/tree/2bd04c41b43ff561c164bbf2810fd2eb58c5f570):
[main.cpp](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/src/main.cpp),
[mod_runtime.cpp](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/src/mod_runtime.cpp),
[memory.c](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/src/memory.c),
[boot_state.c](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/src/boot_state.c),
[mod_snapshot.h](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/include/mod_snapshot.h),
[mod_snapshot.c](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/src/mod_snapshot.c),
[pst_wire.h](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/include/pst_wire.h).

The actual title patch `psxrecomp-two-seat-probe.patch` already sets
PSX_MOD_SESSION_RESOURCES on psx-runtime. main.cpp's start_mod_session calls
psx_mod_memory_begin_session before mod_runtime_activate_plugins, which
invokes host reset callbacks then active plugin callbacks. The forced netplay
plan includes btj.coop.ingress. memory_init subsequently clears ordinary RAM,
not the mod arena high-water marks. Session-owned layout is thus available
without new runtime code or validation bypass.

Schema 1 only worked after both late allocations. The pinned runtime checks
exact MODMEM allocated lengths and its layout cookie before restore. The provider
reserves the same original arena sizes (ARENA_BYTES and GPU_BLOCK*GPU_BLOCKS)
once at the existing host-only activation callback. Crucially, reserved bases
are separate from the live private_storage and gpu_storage. The original
constructor and draw paths publish those live pointers only at their original
edges. No guest calls in activation; no change to default lazy allocation
when the experiment is disabled. Partial failure is fatal during experimental
activation, not a second fallback allocation. The host reset hook clears
reservation handles; runtime owns actual memory reset.

The real MODMEM serializer already stores both Expansion-1 and GPU DMA
backing bytes. The host provider writes only 14 little-endian words (56 bytes):
actor addresses, generation, constructor tick/flags, GPU base, draw tick and
used lengths. It uses upstream pst_wire, validates against the session's
reserved bases (not the currently live pointers), and admits three shapes:
pre-constructor, constructed before GPU use, constructed with GPU use. It
rejects failed constructor, malformed host fields, impossible lengths and
nonmatching arena bases. A fresh process with the same allocation plan can
validate a constructed host image even before its actor exists. Read restores
only host mirrors without allocation or guest calls; local diagnostics and
view cache are reset. Readiness rejects active projection/local-view scope, frozen render pass,
active dirty-RAM instruction span and open region-list transaction. It checks
pointer ownership before guest reads. Readiness is distinct from validity
of a payload: a failed but safely quiescent actor can validate a previous
good image, while capture rejects invalid live fields. Actual UI load paths
may still require a pre-load backup, so this is not a promise of recovery
from every failed state.

## Local view boundary

[render_pass.c](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/src/render_pass.c)
uses its dedicated checkpoint_save/checkpoint_restore and mod-arena journal,
not the persistent MOD_HOST provider. The watchdog can longjmp out of a
guest drawing callback; arbitrary title C statics are not restored by that
checkpoint. Schema 3 captures just the same canonical host mirrors plus
the projection-active flag on the existing local-view caller's stack. Normal
callback exit checks and repairs any change before image commit (returns
failure if changed); the outer caller checks again after runtime restore,
including watchdog abort. Neither check resets local-view counters/caches
or writes guest memory. Unexpected host escape rejects qualification.
Persistent restore still invalidates derived presentation state separately.
This is opt-in, not a change to the original v50d render path.

The v50d real-input driver has an explicit --snapshot-probe opt-in, exact
binary identity and evidence gate. Both peers must report one identical
valid reservation and every accepted P2 view must have a successful guard
witness at the same tick; no host escape or snapshot-unready marker passes.
Use existing route arguments and optional --link-profile / --exercise-world.
The mode does not turn on save/load or rollback.

## Reproduce tests

Use exact pinned PSXRecomp checkout, with the original build flags:
```sh
ROOT=/path/to/psxrecomp
mkdir -p /tmp/btj-snapshot-unit
printf '%s\n' 'int mod_runtime_snapshot_package_active(const char *id);' > /tmp/btj-snapshot-unit/mod_runtime.h
cc -std=gnu11 -O2 -flto -ffunction-sections -fdata-sections \\
  -I /tmp/btj-snapshot-unit -I "$ROOT/runtime/include" -I "$ROOT/runtime/src" \\
  coop/test_native_snapshot.c "$ROOT/runtime/src/mod_snapshot.c" \\
  "$ROOT/runtime/src/psx_ram_geometry.c" -Wl,--gc-sections \\
  -o /tmp/btj-snapshot-unit/test
/tmp/btj-snapshot-unit/test
/tmp/btj-snapshot-unit/test write /tmp/btj-snapshot-unit/synthetic-sections.bin
/tmp/btj-snapshot-unit/test read /tmp/btj-snapshot-unit/synthetic-sections.bin
rm /tmp/btj-snapshot-unit/synthetic-sections.bin
```
The test includes actual memory.c using the upstream test's section-GC
approach and links actual mod_snapshot.c. Only the package plan, title host
fields and hardware paths outside this unit are stubbed. The handoff file is
a disposable concatenation of synthetic MODMEM and MOD_HOST sections, not a
new game save format. Writer and reader are independent processes.
Test evidence on Linux:
- Upstream test_mod_memory_snapshot PASS.
- Schema/registry/roundtrip/negative/layout/readiness PASS.
- Independently launched synthetic section writer and cold reader PASS.
- ASan/UBSan unit PASS (LSan disabled due sandbox restriction).
- Normal and experimental full ingress translation unit object builds PASS
  with exact pinned headers plus existing repo reserved actor input and
  instruction hook header patches; only experimental object references
  provider registration and probe-v3 identity.
- Unit host guard clean, unexpected mirror write and simulated nonlocal watchdog exit PASS; dirty span/frozen-pass readiness checks PASS.
- Python integrated evidence/actual loopback and new probe gate tests: 19 passed.
- Partial allocation failure cannot retry/grow; repeated activation helper
  calls are idempotent; cold reader restores both memory arenas and actor
  host mirrors from empty live handles; same-session reset reproduces layout
  cookie; interfering allocation invalidates both unchanged validators.

## Remaining release gates

The allocator-shape blocker is resolved at unit level; no generated runtime
was linked or retail game booted in this assist turn. Prior Ember v49b live
route passed under its unmodified profile; v50 native effects synthetic batch passed. Neither qualifies probe-v3.

1. Run actual probe-v3 two-peer start, normal input, paused gameplay,
   local-view internal capture and clean session rematch. Check both arena
   layouts and canonical digests stay identical. Verify provider readiness
   inside real renderer and restore paths; ensure caches and counters stay
   presentation-local. Test with other allowed plugins or reject mismatched
   allocation plans. Do not bypass existing validators.
2. Run actual full PST save/load after original input and shared pickups,
   in same session and clean process; compare both HP/lives, station/score
   ledger, checkpoint, native state/digests, replayed inputs and local view.
3. Only then enable savestates and rollback independently. Persistent shared
   save ownership, reconnect and cross-level transitions need end-to-end
   testing. Do not replace original memory cards or claim complete campaign.

No retail image, BIOS, generated code or upstream runtime source is published
by this patch.

Rebased on the v50d native actor factory and generalized death recovery. The existing qualification driver retains its death-recovery gate. The live v50d probe route is not yet qualified.
