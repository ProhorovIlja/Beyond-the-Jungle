# E22 — reuse native save-state slots in the existing System menu

Base E21: 32299e2b8d00d62fedc302b420b3ba469725b0b6.
Branch: native-save-menu-integration, separate from main / Ember co-op.

## Verified existing functionality — do not reimplement

At the pinned PSXRecomp revision 2bd04c41b43ff561c164bbf2810fd2eb58c5f570:
- `runtime/include/savestate.h` defines 12 manual slots, a separate quick
  slot, existing per-game/BIOS/disc/content namespace, compatibility checks,
  thumbnail sidecars, safe-boundary requests and status/notification API.
- `runtime/src/main.cpp` already contains the F7 save-state menu (default
  keyboard binding) and configurable gamepad shortcut. It also handles
  quick save/load, titles' availability rules, save/load request submission
  and notifications. The native menu has its own existing presentation and
  must remain unchanged.
- `mh_state_slot_count/info/available/save/load` are already provided by
  `PsxMenuHost`; they use the same manual slots. `mh_state_request` stages
  an owner-thread request in `g_ovl_state_req`; the normal host loop consumes
  it via `savestate_submit_slot`, which retains the native safe-state and
  input-restoration path. A return value of 1 is only acceptance/staging.
- The pinned recomp-ui model already includes the standard STATE_SLOT,
  SAVE_STATE and LOAD_STATE catalog rows and `recomp_runtime_ui_confirm`.
  The PSX provider did not opt into these three rows. The missing connection
  is presentation integration, not storage, serialization, another save menu,
  another save directory, or another progress engine.

## Implemented
E21 exact-pinned generator now enables those existing rows under System
only when the runtime's complete public manual-slot interface is available.
The existing RuntimeMenuBridge performs the zero-based host request; the
existing standard UI exposes one-based slot numbers and uses the existing
confirmation and status functionality. A thin StockSaveControls adapter keeps
only the currently selected slot, cached occupancy, host availability, and
consent to the specific slot/action/occupancy/mtime. No new save engine.

- Slot selection is not a save operation; replaces the standard generic
  “Saved” message for this selector with a truthful selected-slot status.
- Both save/overwrite and destructive load need a fresh confirmation.
  Confirmation is bound to the current slot, direction and metadata; if
  occupancy/mtime changes, a new confirmation is required. Native ABI reports
  modification time in whole seconds; equal timestamps do not prove content
  identity. No promise of concurrent-file detection beyond ABI metadata.
- Navigation, focus loss, controller removal, close/detach or loss of host
  permission invalidates adapter consent. The existing model owns the prompt
  lifetime (rendered frames); no independent timer/background task.
- Load is disabled when the host reports no state. Slot actions become
  disabled when the native host refuses them, netplay is active, or a stock
  renderer/settings restart is pending. Recheck policy and slot metadata at
  request, rather than trusting a cached rendered row. No per-frame disk
  inspection: metadata read on open, selection, restoration of capability,
  and actual request. UI availability follows regular owner menu ticks.
- An accepted request closes the existing menu and drops its held pause
  exactly as required by the ABI. Actual completion/refusal notification
  remains the native runtime's job. A rejected request leaves the menu open.
- No native .pst or memory-card files opened or written by this adapter,
  no quick-slot changes, no host hotkey changes, no autosave schedule,
  and no new dependency.

## Scope and next integration boundary
This is for the host runtime menu, not a reconstruction of the retail game's
guest menu/Memory Card screen. In-game memory-card saves remain separate.
The existing runtime quick-save file is not an automatic checkpoint. For
future offline checkpoint autosave, identify the actual game checkpoint and
level-transition events and reuse the native safe-boundary request path;
do not infer a checkpoint from proximity to a presumed landmark or create a
second independent save format. Online shared saves and co-op respawn remain
Ember/runtime work. Do not reuse the offline menu for netplay synchronization.

The current host ABI does not expose a completion ID, a pending-request
query or a transaction over the slot's filesystem identity. The pinned host
stages requests and subsequently consumes them via savestate_submit_slot,
which has its own netplay routing. This adapter refuses online requests at
submission; a session transition between host acceptance and consumption
or competing save requests remains a runtime-owned edge case. Before shipping
with co-op, ensure the runtime validates at consumption and does not permit
an offline request to become an online action. Do not modify Ember's branch
from this work. Existing native F7, titles, netplay and runtime must be tested
on the target build. No actual retail save/load, Windows executable or
graphics backend validation performed.

## Source and research pin ledger
- https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/include/savestate.h
  blob 1fcf6731869303b2213f962bcfb67dcf5949242d
- https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/src/savestate.c
  blob 64ecbae72e504843a01568749bf828ebd299d280
- https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/src/main.cpp
  blob 4bcea640f10eddb7eadd447a11865e0cc15629c7
- https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/include/psx_menu_host.h
  existing SDK contract used by E17/E21
- https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/docs/TCP_COMMANDS.md
  blob e9bae5be5a9c47dbfaffb87540ab701e3867cdac; future actual runtime
  validation can use the existing savestate_status and overlay_status probes.
- https://github.com/Alexbeav/recomp-ui/blob/11918821052db9d29f741cddce8f70ac43fe5731/src/common/recomp_runtime_settings.c
  blob 5358de4419b5c1b3142b2835355f96895d43309d
- https://github.com/Alexbeav/recomp-ui/blob/11918821052db9d29f741cddce8f70ac43fe5731/src/common/recomp_runtime_ui.c
  blob c486675c4a0e36533840d497ad2dd9a19375e255
- https://github.com/RetroPortingToolKit/recomp-ui/blob/master/docs/RUNTIME_UI.md
  architecture guidance only, not a change of source pin.
Pinned local SDK/provider sources used for compilation, not bundled.
recomp-ui MIT license at exact pin (see E21); no upstream source copies added.

## Evidence and reproduction
GCC 14.2 strict C++17: thin adapter 52 checks; existing bridge regression 49;
real exact stock model, draw provider, ImGui CPU core and renderer, and real
SDL2 dummy window and virtual controller integration 169 checks (includes
106 E21 checks), 9 CPU render frames. Host callbacks and GL submission
boundary are test fixtures. Tested first/last slot mapping, empty-load
restriction, no write on first confirm, focus/navigation cancellation,
metadata change, native queue refusal, pause/menu close, online and title
policy gates; adapter also tests missing capability, count changes, restart
policy, stale confirmation and no disk polling. ASan+UBSan: 52 adapter, 169
integration (patched provider and test TUs instrumented; stock C/ImGui
objects not instrumented; leak detection disabled in sandbox). Exact pin
validation, CRLF acceptance, dirty pin and in-tree output refusal passed.

CMake unavailable in environment; direct compiler validation. The E21
consumer entry point is unchanged. For explicit local test, use existing
pinned SDK checkouts and SDL2 2.26+ (Windows PowerShell):
```powershell
$Runtime = "C:\path\to\psxrecomp\runtime"
$Ui = "C:\path\to\recomp-ui"
$Sdl = "C:\path\to\SDL2\cmake"
cmake -S enhancements -B build-provider "-DPSXRECOMP_INCLUDE_DIR=$Runtime/include" "-DRECOMP_UI_SOURCE_ROOT=$Ui" "-DSDL2_DIR=$Sdl" -DENHANCEMENTS_SETTINGS_PROVIDER_TEST=ON
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
cmake --build build-provider --config Release
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
ctest --test-dir build-provider -C Release -R "enhancements_(settings_provider|stock_save_controls|runtime_bridge)" --output-on-failure
```
Full Windows executable remains to be built/tested by the authorized title
checkout; ZIP is a source-stage backup, not a game build.
