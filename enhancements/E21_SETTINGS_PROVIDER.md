# E21 — integration of the tabbed settings panel into the existing provider

Base E20: 5acd6af3d1ce7bf75c61c5e286678d4a27d75216.
Branch: settings-provider-integration. No changes to main, Ember's co-op
branch or the title's proprietary content.

## What runs now at the provider boundary
The pinned stock PSX menu has a new Graphics > Settings panel action in the
opt-in build. It opens E20 inside the stock GL thread's existing ImGui frame
and font atlas. Back returns to the stock section; F10 / Ctrl+L / same-pad
Back+L3 continue to toggle the stock menu. Arrow keys, Enter, Escape,
Page Up/Down, controller D-pad, left stick, face buttons and shoulders
navigate with one dispatcher. A local controller can be assigned explicitly.
Mouse motion, left clicks and wheel are transported as bounded scalar events
and converted to logical coordinates in the render thread before NewFrame.
Stock menu itself remains keyboard/controller operated; mouse is enabled
inside the new panel only. Existing stock menu pause, disc, quit and other
actions remain available. No game-specific UI or content is recreated.

The owner handles actual host writes, including the stock restart flag for
restart-only session rows. Proxy video_apply updates the stock working copy;
VSync is read-only if a mod overrides it. No restart is requested on a
currently active netplay session, including if it started after a pending
restart-only change. The runtime still decides every mutation; E17
conservatively disables edits during netplay. Mouse commands are processed on
regular owner calls to p_is_open or incoming SDL events; the retail host's
paused event loop has not been exercised. The provider does not implement
global synchronized co-op pause: that remains Ember/runtime policy.

ImGui APIs are used only on the provider's GL owner thread. The upstream
provider lock serializes lifecycle, event and draw callbacks, while E20's
immutable mailbox retains its own lock. The draw method does not call host
settings callbacks. Generated code is not committed; no new dependencies,
SDK copies, assets, fonts, game code, BIOS, BIN/CUE or soundtrack included.

## Authorized local build integration
The existing title CMake calls psxrecomp_add_game_runtime(psx-runtime ...).
Immediately after that call, in the consuming authorized checkout:
```cmake
include("path/to/enhancements/settings_provider_integration.cmake")
enh_add_settings_provider(psx-runtime "${RECOMP_UI_ROOT}")
```
Use actual runtime target (the integration checks it contains exactly one
copy each of the two known source files) and CMake 3.17+ with Python 3.
No downloads and no edits to upstream checkout are performed: exact Git
blob SHA verification, two generated sources in the build directory, then
replace the two source entries on that target. CRLF checkout is supported.
Any mismatch fails closed before replacement. The helper is deliberately
opt-in, and mutually exclusive with E19's separate wrapper, in either CMake
call order. Do not separately install the E19 input wrapper. Reuses all
existing SDL/backend/ImGui link settings. Existing upstream license stays in
the original checkout. If different source pins or target layout are used,
revalidate rather than weakening checks.

After provider attach, on the host main thread, selecting a local controller
is optional:
```cpp
extern "C" void enh_settings_provider_set_controller(int assigned, std::uint64_t id);
// id is the actual SDL joystick instance ID, not a network player ID.
enh_settings_provider_set_controller(1, local_device_id);
```
Call with assigned=0 to clear assignment. Polling input suppression and guest
held key resync remain the runtime's responsibility. The provider supports
the currently selected controller, not split-screen or shared physical input.
Physical prompts are from the existing SDL adapter/default menu bindings;
actual title gameplay rebindings remain separate. Analog navigation emits
direction edges (return to neutral/re-enter), not a new continuous hold
repeat algorithm. No second ImGui context or graphics backend added.

## Exact references
- recomp-ui MIT (Copyright 2026 Matthew Stanley):
  https://github.com/Alexbeav/recomp-ui/blob/11918821052db9d29f741cddce8f70ac43fe5731/LICENSE
- provider model blob 688e448ccd771a58ab4ce625aefb047716c4729e:
  https://github.com/Alexbeav/recomp-ui/blob/11918821052db9d29f741cddce8f70ac43fe5731/src/consoles/psx/psx_menu_provider.cpp
- provider draw blob e370961adbc5c6fb019b0a4269069392bc40ca48:
  https://github.com/Alexbeav/recomp-ui/blob/11918821052db9d29f741cddce8f70ac43fe5731/src/consoles/psx/psx_menu_provider_imgui.cpp
- real stock model and renderer test inputs (same exact revision):
  https://github.com/Alexbeav/recomp-ui/tree/11918821052db9d29f741cddce8f70ac43fe5731/src/common
  model c486675c4a0e36533840d497ad2dd9a19375e255,
  settings catalog 5358de4419b5c1b3142b2835355f96895d43309d,
  renderer a8f8fc3c78f56a5b5dcc2925dc165fea1302ff07.
- https://github.com/Alexbeav/recomp-ui/blob/11918821052db9d29f741cddce8f70ac43fe5731/recomp_ui.cmake
  confirms both source files are directly added to the consuming runtime target.
- https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/include/psx_menu_host.h
  provider ABI and thread/lifecycle contract.
- https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/runtime.cmake
  launcher target integration.
- https://github.com/ocornut/imgui/issues/6895
  input events should be queued on the polling thread, submitted on render thread.
- https://github.com/ocornut/imgui/blob/master/docs/BACKENDS.md
  input and framebuffer scale contract. Actual test uses pinned ImGui 1.91.9b,
  not current master. Sources used locally checked against Git blob hashes.

## Test reproduction (PowerShell; one explicit run)
```powershell
$Runtime = "C:\path\to\psxrecomp\runtime"
$Ui = "C:\path\to\recomp-ui"
$Sdl = "C:\path\to\SDL2\cmake"
cmake -S enhancements -B build-provider "-DPSXRECOMP_INCLUDE_DIR=$Runtime/include" "-DRECOMP_UI_SOURCE_ROOT=$Ui" "-DSDL2_DIR=$Sdl" -DENHANCEMENTS_SETTINGS_PROVIDER_TEST=ON
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
cmake --build build-provider --config Release
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
ctest --test-dir build-provider -C Release -R enhancements_settings_provider --output-on-failure
```
The actual test uses the real patched model and draw TU, real upstream C menu,
stock renderer and CPU ImGui core/atlas, real system SDL2 dummy window and
virtual-controller event queue. Fixture host callbacks and fake OpenGL
submission boundary prevent false claims about real GPU or retail gameplay.

## Results
- GCC 14.2 strict C++17: both generated provider translation units compile.
- Actual linked integration test: 106 checks, 9 real CPU ImGui draw frames.
  Stock F10/open, Graphics action entry, tabs via keyboard/virtual pad,
  rejection of second-device shoulder, keyboard prompt switch, real pointer
  click and cancel, audio apply/readback, return to old menu without
  unpausing, restart-only PGXP applies with stock restart on close, no
  relaunch if online begins before close, netplay disabled mutations,
  detach. Both stock and new CPU draw data have nonzero vertex counts.
- ASan+UBSan: 106 checks, 9 frames, instrumented patched provider and test
  (upstream C model/renderer/ImGui objects not instrumented; leak detection
  disabled in this sandbox).
- Pin verifier: exact, CRLF conversion, changed source rejection, in-tree
  output rejection passed.
- E19 regression rebuilt and linked: 102 checks passed.
- SDL3 3.2 bridge translation unit compiles; full SDL3 stock provider/build
  not linked, SDL3 runtime not present.
- CMake unavailable here; consumer helper and Windows reproduction authored,
  not executed. Actual GPU, Vulkan presentation, fullscreen, physical
  gamepad, retail runtime executable/BIOS/gameplay and co-op remain untested.
  New Windows downloadable build not produced. This is a tested opt-in
  provider integration, not a port-wide merge.
