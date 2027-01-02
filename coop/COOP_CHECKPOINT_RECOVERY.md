# Online checkpoint recovery (experimental, v72 / netepoch4)

Reuse PSXRecomp's existing coordinated state save, compatible-slot probe,
state transfer, apply barrier and hard resync. Existing title checkpoint
commit events for either seat are the only new trigger; there is no new
game state, networking protocol, progression system, or save format.
Only the online native campaign probe build receives the patch; LAN and
ordinary builds stay unchanged. Rollback remains excluded pending native
qualification.

## Explicit developer opt-in
Set `BTJ_COOP_CHECKPOINT_SLOT=11` in the **host** process environment
(or another explicitly chosen unused stock slot 0–11). The chosen slot
is overwritten by checkpoint saves: reserve it exclusively for this
test. No default slot, no implicit overwrite, no new save UI. The
ordinary host manual SAVE/LOAD remains available through the runtime.
The bridge records a recovery receipt only after the stock SAVE completion
path and stock compatibility/CRC check. A new accepted save invalidates
the previous receipt before replacing the same slot. Failure during
replacement is not recoverable through the receipt; retain manual backups.

On network silence timeout (not explicit BYE) with a completed, unchanged
receipt, the host keeps an in-memory recovery ticket for the same lobby
and slot. Both players return to the lobby using the stock path. A new
ready/start with the same room and host process consumes the ticket and
uses the already existing coordinated LOAD after content and memory-card
agreement. The host checks a compatible file and the exact recorded
size/CRC first. LOAD refusal or incomplete stock synchronization fails
closed to the existing soft-return path. New lobby, changed slot,
disabled feature, explicit disconnect, or host restart has no automatic
ticket. No same-person authentication, host migration, seamless mid-level
drop-in, full restart recovery, result autosave or boss-specific save
policy is claimed. This is a developer recovery checkpoint, not a
player-facing quicksave feature. Online compatibility epoch 4 deliberately
separates this build from older online profiles; previous online states
may be incompatible.

## Evidence
- Exact PSXRecomp commit `2bd04c41b43ff561c164bbf2810fd2eb58c5f570`,
  runtime source blob `0440059c13f81eeb1d77b658157a7be9eada9a6f` verified.
- Runtime patch and prior reserved-actor netplay hunk apply to that source.
- 69 compiled C adapter assertions, 69 under ASan/UBSan (LeakSanitizer
  disabled because the container's ptrace configuration rejects it).
  Stock APIs mocked, including accepted vs refused transfers.
- 16 Python checks: existing network mode, online identity, exact two
  event transform and fail-closed missing/duplicate event detection.
- The previous real WSS/ICE/TURN hard-rejoin and synthetic state-transfer
  evidence is in COOP_WSS_SESSION.md. This adapter has not been executed
  inside the retail title or full PSXRecomp CMake build; Windows and public
  WAN remain unqualified. Rust server epoch update not compiled here.
