# Native online recovery integration (v73 / netepoch5)

Integrated against Ember v73 edc3218ae9c69b127e771e5df6335040f69e5b86,
which already includes v71 online transport and actual native Craters play.
Preserve all of Ember's game/controller/scene/rollback work and use the
existing PSXRecomp coordinated state save, compatible-slot probe, state
transfer, apply barrier and hard resync. Existing successful checkpoint
events for either seat are the only automatic trigger; no new game state,
network protocol, progression system, or save format.

## Online state isolation and explicit developer slots

When an online lobby host binds stock saves, use the existing
`savestate_configure` path to bind PSTs under the current BIOS-scoped
state directory's `btj-online` subdirectory. Restore the exact previous
state directory on shutdown; the original guest state/card sandbox and
host guest-card sandbox remain intact. This isolates host online state
slots from solo; it does not isolate the host's own original memory card.
Failure to bind the online state directory returns to the lobby, rather
than writing checkpoint state into the solo directory. No old state is
automatically moved or overwritten.

Set `BTJ_COOP_CHECKPOINT_SLOT=11` in the **host** process environment
(or another explicitly chosen unused stock slot 0–11). Optionally reserve
`BTJ_COOP_CHECKPOINT_ALT_SLOT=10` as a second distinct slot. Without a
valid primary the autosave bridge is disabled. A specified invalid or
duplicate alternate disables it, rather than silently reverting to
single-slot overwrite. These are developer slots, not a new game save UI.
Use unused online slots; the bridge deliberately overwrites these slots.
With two slots, each accepted save writes the non-current slot. The last
completed, compatible, CRC-verified checkpoint remains available if the
next save fails or the network drops during a write. Single-slot mode
still invalidates its receipt before overwrite. Manual coordinated LOAD
invalidates a previous checkpoint receipt so an abandoned future is not
restored after reconnect. The ordinary stock manual SAVE/LOAD remains
available; manually modifying a reserved slot can invalidate its receipt.

A hard network silence timeout (not explicit BYE) with a completed,
unchanged receipt arms a same-room host-process recovery ticket. Both
players return to the lobby by the stock path. A fresh ready/start in the
same room consumes the ticket and uses stock coordinated LOAD after
content/memory-card agreement. Host checks the state compatibility and
recorded exact size/CRC. Recovery completion is observed at the **actual**
stock LOAD_READY admission transition, before load_sync_done is cleared.
A load failing to reach this transition fails closed. This corrects the
v72 adapter's incorrect post-reset load_sync_done check.

To select an existing stock checkpoint after restarting the host process,
explicitly set `BTJ_COOP_RESUME_SLOT` to one of the chosen checkpoint
slots. This is a one-shot startup opt-in (not auto-selection of latest
file). Compatibility and readback are checked through the same stock
functions; an invalid selected state returns to the lobby. A different
room, changed slot policy, graceful exit or fresh process has no
automatic in-memory ticket. This is a developer recovery checkpoint,
not a player quicksave feature, or authority to bypass boss rules.

## Verification

- Exact v73 ingress blob 7b94dfd537ace9481fdaf932de733b65e72c5d38:
  exactly two event insertions and one online identity v73-netepoch5.
- Exact PSXRecomp commit 2bd04c41b43ff561c164bbf2810fd2eb58c5f570,
  source blob 0440059c13f81eeb1d77b658157a7be9eada9a6f verified;
  updated patch and v73 reserved-actor netplay hunk apply.
- 96 compiled C policy checks, 96 ASan/UBSan (LeakSanitizer disabled
  due to container ptrace limits); real filesystem namespace test
  with mocked stock binding; 16 Python checks.
- Real local WSS client + actual pinned recomp-net ICE/libjuice TURN,
  6/6 scenarios (3 normal rematches, 3 hard loss/rejoins; 12 sessions,
  24 peer match runs). Same production checkpoint header drives a real
  SAVE coord probe and real LOAD hash probe, synthetic state files and
  actual transfer; the second SAVE is initiated but not completed,
  a partial alternate file is written, then the prior 262144-byte
  checkpoint is transferred to a fresh guest and compared byte for byte.
  Real ready probe, resync, prime and first resumed admission run before
  policy completion; 160 matching ticks per peer run, digest b828dbff.
  The fixture does not serialize or apply PSX machine state; the stock
  full title runtime SAVE/LOAD integration is not yet executed here.
  Fixture signaling is not the production Rust server; server patch
  applies but Rust compiler is unavailable. Local libjuice candidate
  warnings remain nonfatal; no public WAN or Windows game build tested.
- netepoch5 separates from prior online builds. Prior online PSTs may be
  incompatible and remain in their previous folders.
- Unqualified: actual full title autosave/recovery, seamless in-level
  drop-in, peer identity authentication, host migration, results autosave,
  in-boss rule qualification, entire campaign and public WAN.

See evidence/wss-checkpoint-rotation.log and evidence/checkpoint-recovery-v73*.
See COOP_WSS_SESSION.md for the previous hard-loss tests and references.
Online-only non-fixture delay-sync profile remains the build gate until
native rollback recovery is actually qualified.

## v73.1 concurrent integration

Ember advanced to dcfb298be0a73be807769303c6742ef6ce08ec39 while the
checkpoint work was running. Retain its full tree, native Craters action
and playable state evidence, native direct Level06/Level08 and boss13
entry evidence. Both branches independently added the stock SAVE tick
coordination to the network harness. The combined harness keeps the
more complete hard rejoin/alternate checkpoint policy and incorporates
Ember's tick-timeout diagnostics and coordination trace. Its Python
runner already prints all peer output before assertions. The native
title ingress and builder baseline were unchanged by v73.1.

Final combined v73.1 rerun (wss-checkpoint-rotation-v731.log) passed all
six scenarios with all three alternate-write failure cases restoring slot
2, 24 peer runs and digest b828dbff. Together with the preceding run:
12 scenarios, 24 sessions, 48 peer runs, six deliberate hard guest losses.

## netepoch6 account guard
See COOP_AUTHENTICATED_RECOVERY.md. Same-account recovery uses the
upstream member account field when available; the host can still admit
an anonymous replacement to an anonymous room. A different signed-in
account or missing seat blocks automatic LOAD while retaining the
validated same-room receipt. Prior netepoch5 states may be incompatible.
