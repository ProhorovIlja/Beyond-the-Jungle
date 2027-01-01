# E19 — native stock menu input adapter (2027-01-01)

Base: graphics-calibration, 46c5bbbe07e4e96ee95838c20ec0a41afd1237eb.
Separate stock-menu-input branch; no changes to main, Ember or original title
source/installation.

## Verified finding
The reference title's public submodule pins are PSXRecomp
2bd04c41b43ff561c164bbf2810fd2eb58c5f570 and recomp-ui
11918821052db9d29f741cddce8f70ac43fe5731. At that actual UI pin,
psx_menu_provider.cpp p_attach supports single-disc titles, contrary to the
older docs/header comment saying the default attaches only for multi-disc.
The stock provider already owns display/graphics/audio/system settings and
native slot/exit policies, and its GL draw uses its existing UI. The pinned
SDL2 event handler does not translate menu events; SDL3 handles keyboard and
digital pad but not analog axes and suppresses mouse interaction. No verified
public extension API adds arbitrary rows to this already-created stock model.

## Implementation
- Header-only semantic event routing and an actual PsxMenuProvider wrapper,
  compiled against exact public SDK. Delegates attach/draw/open/close/detach
  to the existing stock provider, and invokes its public semantic menu input.
  Does not create a replacement renderer, context, font, menu or game loop.
- SDL2 and SDL3 translators: F10/Ctrl+L, keyboard arrows/accept/back,
  D-pad, south/east buttons, left stick with radial deadzone, hysteresis,
  dominant-axis direction. Stick directions are edge-triggered rather than
  repeated by a timer; keyboard directional repeat is allowed, accept/back
  and opening chord are not repeated. The original Back+L3 chord is retained.
- Chord must come from the same controller. One local controller owns a menu
  until close/removal; optionally bind owner via actual runtime device ID.
  Focus loss, device removal, external open/close and held controls at menu
  entry handled. Wrong-window events not delegated. Matching consumed key/
  button releases remain consumed after close. Raw joystick duplicate events
  and mouse input are swallowed while the menu is open, but are not used to
  activate rows. No remote guest input, network policy or pause policy change.
- Explicit registration only before window opens; refuses existing non-stock
  provider, restores original registry pointer when detached. No background
  input pump, device opening, timers or automatic provider registration.
- Consumer CMake helper adds source to an existing runtime target, inherits
  its SDL and recomp-ui linkage, no extra ImGui or native code duplicated.
  CMake tests are optional and require caller's exact SDK; headers not vendored.

## Consumer integration
In an authorized local runtime build that already links the stock recomp-ui
provider, after defining the runtime target:
```cmake
include("path/to/enhancements/stock_menu_integration.cmake")
enh_add_stock_menu_input(psx-runtime
  "${PSXRECOMP_ROOT}/runtime/include"
  "${RECOMP_UI_ROOT}/src"
  "3")
```
Use actual target name and SDL major (2 or 3). Before opening the game window,
after title-specific provider selection and on the owner thread:
```cpp
extern "C" int enh_install_stock_menu_input();
// A failure preserves the existing provider; do not overwrite it.
(void)enh_install_stock_menu_input();
```
Optional explicit local-device assignment API:
```cpp
#include <cstdint>
extern "C" void enh_stock_menu_set_controller(int assigned, std::uint64_t id);
```
Use the host's actual SDL joystick instance ID. This is not a network player
ID. Existing runtime owns input suppression for polled controls/guest held
state and must resync on menu entry/exit. Event-level capture alone cannot
guarantee guest polling is blocked. Existing provider keeps its GL/thread
lifecycle and original menu/pause/save policies. Do not opt it in for a
Vulkan-only provider without proving compatible presentation.

This uses the stock menu rather than connecting E16/E17's separate tab/edit
model to its rendering. Actual custom tabs, mouse hit testing, prompt art,
right-stick mappings, remapping and E17 staged edit activation still need
an authorized frontend integration. Existing stock renderer hardcodes prompt
labels; do not claim automatic glyph changes. No game-specific UI or content
is recreated.

## Sources (exact pins)
- https://github.com/alexbeavs-ps1-ports/pitfall-3d-beyond-the-jungle-recomp/tree/main
  prior reference title CMake already links recomp-ui, identifies framework/UI submodules.
- https://github.com/Alexbeav/recomp-ui/blob/11918821052db9d29f741cddce8f70ac43fe5731/src/consoles/psx/psx_menu_provider.cpp
  p_attach and session callbacks.
- https://github.com/Alexbeav/recomp-ui/blob/11918821052db9d29f741cddce8f70ac43fe5731/src/consoles/psx/psx_menu_provider_imgui.cpp
  existing SDL3 and GL draw, SDL2 no-op.
- https://github.com/Alexbeav/recomp-ui/blob/11918821052db9d29f741cddce8f70ac43fe5731/src/recomp_ui_psx_menu.h
  blob 0b0fc2501b3deb729bdbb1c8af0a8068f0563042.
- https://github.com/Alexbeav/recomp-ui/blob/11918821052db9d29f741cddce8f70ac43fe5731/src/recomp_runtime_ui.h
  blob 272b19bab4cb1d5b74e7d60db9bd2efce0a545e0.
- https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/src/psx_menu_host.c
  real registry blob 98ec98a1928acc7d06ea7f43c2d3d955a87d24cf.
- https://github.com/libsdl-org/SDL/blob/release-3.2.0/include/SDL3/SDL_events.h
  blob 1323e9f0b64450765f482e2b458b928ab3ff8851.
SDK sources used locally for compilation; not bundled or committed.

## Test evidence
GCC 14.2 strict warnings C++17: 102 assertions using exact upstream registry
source, test stock provider callbacks and actual SDL2 virtual gamepad event
queue. ASan+UBSan passed all 102 (leak detection disabled due to sandbox
ptrace limitation). Actual system SDL2 library linked; SDL3 3.2 public
headers compile the consumer installation source, SDL3 runtime not linked.
Both SDL2 and SDL3 install translation units compile. Existing stock renderer
not linked/executed in tests. No physical Windows controller, retail game
execution, co-op or actual graphics output verified. CMake helper registered,
CMake unavailable locally. No new playable build.

PowerShell local optional test (existing SDK and SDL2 development packages):
```powershell
$Runtime = "C:\path\to\psxrecomp\runtime"
$Ui = "C:\path\to\recomp-ui\src"
$Sdl = "C:\path\to\SDL2\cmake"
cmake -S enhancements -B build-stock-menu "-DPSXRECOMP_INCLUDE_DIR=$Runtime/include" "-DPSXRECOMP_MENU_REGISTRY_SOURCE=$Runtime/src/psx_menu_host.c" "-DRECOMP_UI_INCLUDE_DIR=$Ui" "-DSDL2_DIR=$Sdl" -DENHANCEMENTS_STOCK_MENU_SDL2_TEST=ON
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
cmake --build build-stock-menu --config Release
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
ctest --test-dir build-stock-menu -C Release -R enhancements_stock_menu_input_test --output-on-failure
```
