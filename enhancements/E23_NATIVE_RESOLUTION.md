# E23 — native resolution catalog in the stock game menu

Date: 2027-01-01. Base: E22 native-save-menu-integration, commit
4e9f25eeed5b7edcb493b84aa9e8d89d470659c4. Separate branch
native-graphics-settings; no changes to main, Ember's co-op work or retail content.

## Existing engine first

Exact PSXRecomp pin 2bd04c41b43ff561c164bbf2810fd2eb58c5f570:
the built-in Internal Resolution 1.0.0 manifest has **42** choices:
Game default, 1x–32x, Native, 720p, 1080p, 1440p, 4K, 5K, 8K,
Match display and Auto. Auto selects the runtime's adaptive resolution
path, subject to dynamic-resolution, title, command-line and environment
overrides. The engine already clamps to render-backend/device/memory limits.
Do not implement another scaler or make 32x a recommended preset.

Mismatch: stock provider and runtime's legacy session index map expose
only seven fixed choices, and an unrecognized existing value maps to
native 1x. That is misleading for Auto, Match display, 7x, 32x, etc.
The current pin still uses a built-in mod; upstream master documentation
has since moved some preferences into player settings. **Do not mix
master's ABI/config semantics with the pinned runtime.**

Implementation:
- Thin StockResolution adapter discovers the exact existing package,
  feature and choice option, keeps stable choice labels, and resolves
  selected preference by native string, not a local index mapping.
- Graphics > Internal resolution uses the stock menu's original choice
  rendering/input and existing host mod_set queue. No direct file write,
  feature enable, second config, GPU implementation or automatic restart.
- Host catalog reads at attach and owner tick, not in renderer callbacks.
  Closing/reopening permits a fresh catalog read. One outstanding request
  per opening; if host never reports selected value, do not claim success
  or retry. A return of zero is ambiguous (restart-only/refusal), and the
  user can verify in the launcher. Readback is a selected preference,
  not proof of persistence, actual scale or GPU performance.
- Invalid, disabled, unavailable, changed or absent catalog prevents
  edits. All new mutation requests refused online conservatively, even
  though this native presentation-only option can be host-local in upstream.
  Does not alter netplay or guest simulation. Existing no-catalog legacy
  flow is retained; catalog-present flow removes the misleading old row
  from stock and E20 settings panel to avoid two competing controls.
- Native minimum/dynamic override/supersample options and native launcher
  remain unchanged. The tabbed panel does not yet include a dynamic-choice
  row; use the stock Graphics section for this setting. Future work should
  use a shared catalog for those controls, and validate the actual hardware
  before choosing any automatic recommendation.
- Actual host mod_set queues the command; runtime owns consumption and
  persistence. Host transition races and effective scale confirmation
  must be checked in the authorized title build before release.

## Exact source ledger

- https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/mods/builtin/packages/psx.enhancement.internal-resolution/1.0.0/manifest.toml
  blob c924c9817b040b05b75d586a272bc724477d5541
- https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/docs/MOD_PACKAGES.md
  blob a99bf9b16be6b004fcff4f8ec5da86acca0b1e4f
- https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/src/main.cpp
  blob 4bcea640f10eddb7eadd447a11865e0cc15629c7
- https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/src/dynamic_resolution.c
  blob e99e75aab0af7e3b7b1af10b6f6a4a0de444a6a1
- https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/src/launcher_player_settings.inc
  blob 44121eba3e751084e3ff022ea1ca4593a31ceb93
- https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/recompiler/src/player_settings.h
  typed preferences are a different surface from the internal-resolution mod.
- Existing recomp-ui pin 11918821052db9d29f741cddce8f70ac43fe5731,
  model blob 688e448ccd771a58ab4ce625aefb047716c4729e,
  renderer/provider draw blob e370961adbc5c6fb019b0a4269069392bc40ca48.
  Source generation continues to reject changes to either pinned blob.

## Test evidence

GCC C++17 strict warnings-as-errors, actual pinned stock menu model and
ImGui CPU renderer with real SDL2 dummy window and virtual controller;
fixture host and GL boundary. E22 169 checks extended to **210 checks**
and 10 CPU render frames, including native 42-choice catalog, Auto,
Match display, 32x, pending readback, duplicate refusal, uncertain
host response, no automatic restart, hidden legacy row, removal from
panel, netplay refusal, disabled/invalid catalog. E22 adapter 52 and
runtime bridge 49 checks passed. ASan+UBSan: 210 integration checks, patched model/test TUs instrumented (existing draw, stock C and ImGui objects uninstrumented; sandbox leak detection disabled). CMake not installed; direct build used.
Existing CMake integration is unchanged; reproduce via E22 instructions.
No full title launch, actual GPU validation, Windows binary, co-op
integration or auto hardware calibration performed. No proprietary
assets or upstream sources included in this stage backup.
