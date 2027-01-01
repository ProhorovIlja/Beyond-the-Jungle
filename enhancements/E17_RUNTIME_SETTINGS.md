# E17 — runtime settings application (2027-01-01)

Base: settings-navigation, df4df9e4e67a06e3c994dfb0e979dfaf540ecf5c.
Independent runtime-settings branch, not main or the co-op branch.

## Implemented
- RuntimeSettingsMenu connects E16 Navigator requests to the existing public
  PsxMenuHost ABI. A caller supplies its renderer and routes the existing input
  Delta stream. No replacement menu provider is automatically registered.
- Display: window scale, VSync (Off/On/Adaptive/VRR). Graphics: native internal
  resolution choices 1x, 2x, 3x, 4x, 5x, 6x, 8x; PGXP, CRT filter, antialiasing,
  scanlines, smoothing, texture filtering, dithering. Audio: master volume.
  Rows appear only when the runtime reports a valid value. Availability and
  enabled state are separate, and all mutation is refused during netplay.
- Single-setting edit/preview in a modal; left/right or the renderer's explicit
  controls choose a value, accept confirms, back cancels. Page changes are
  ignored in the modal, prompt family still updates, held controls must release
  before normal navigation resumes. Changes do not write until confirmation.
- Fresh readback and policy checks before applying. An external change causes
  a conflict instead of overwriting. VSync preserves every other video field.
- Distinguish queued, restart required, refused, conflict, waiting for readback,
  and host readback match. A match is NOT proof of persistence or effective
  renderer. No speculative automatic retry or rollback. The ABI does not
  provide an acknowledgment for restart; provider must independently verify
  completion or reattach after a real restart. Pending changes prevent further
  mutation; cancellation is only for unapplied edits.

## Provider integration
Owner thread, attach to the existing ABI, call rebuild with measured tab widths,
render navigation.view() and settings.values() with localized labels, and use
RuntimeSettingsMenu::update/click_tab/click_row. Render settings.draft() as a
confirmation modal; click-based adjust/confirm/cancel use settings methods.
RuntimeSettingsMenu::take_close_request reports a normal back request. After a
host action, render the reported Result. On an explicit refresh use
settings.refresh() and rebuild. Provider must own actual pause/menu close and
restart behavior. Do not equate state readback with real GPU presentation.
Capability-gate camera, separate sound channels, renderer switching, graphics
recommendation and HUD on their separately verified data paths; they are not
pretended to exist here. Don't expose a Vulkan switch until the actual backend
and provider are qualified. No motion effects or VSync defaults are silently
changed by attaching this module. No protected assets or SDK headers are bundled.

## Sources
Pinned upstream contract (2026-11-16):
https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/include/psx_menu_host.h
Git blob 773b40356a4acc9930b7cb79b28421ff52bd43ca.
https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/include/host_overlay.h
Git blob 6ed8996632e9fe3864c4c5fad93a661c0c3ab5ff.
Both verified locally by git hash-object; reference SDK, not vendored.
Microsoft XAG 115 (review/confirm edits):
https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/115
Vulkan device discovery, not proof of game compatibility:
https://docs.vulkan.org/refpages/latest/refpages/source/vkEnumeratePhysicalDevices.html

## Executed tests
GCC 14.2.0 C++17 strict warnings (-Wall -Wextra -Wpedantic -Werror):
97 runtime settings assertions with fake host callbacks compiled against exact
upstream SDK; ASan+UBSan passed the same 97 (leak detection disabled due to
container ptrace limitation). E16 navigation regression 41,528 assertions,
runtime bridge regression 49, graphics plan regression 25, all passed.
CMake target added but CMake not present. No actual title/provider, Windows
executable, renderer, game-level save, camera or co-op execution tested.
The real menu renderer and provider integration remain separate gates.

PowerShell from repo root with g++ and exact runtime/include SDK:
```powershell
$Sdk = "C:\path\to\psxrecomp\runtime\include"
g++ -std=c++17 -Wall -Wextra -Wpedantic -Werror -Ienhancements "-I$Sdk" enhancements/tests/runtime_settings_test.cpp -o runtime-settings-test.exe
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
.\runtime-settings-test.exe
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
```
