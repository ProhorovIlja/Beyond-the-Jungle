# E20 — host-owned settings panel

Branch: settings-panel; base E19 commit 82d5a836e5b8973c22c6fdaa2abe07aadf14bcb6.
Co-op integration and main are out of scope. No game assets, BIOS, disc image,
music, font files, external binaries or SDK sources included.

## Implementation
- settings_panel.hpp: owner-thread E17 controller, copy-only rendering mailbox,
  bounded layout, one semantic command in flight, revision checks (including
  fresh host capabilities before dispatch), thread affinity, release gate,
  explicit completion/readback, and caller-supplied physical input labels.
- settings_panel_imgui.hpp: original compact tab strip with overflow arrows,
  visible rows, wheel navigation between enabled rows, clipped labels/values,
  modal edit with Apply/Cancel, readback/restart status and Back. The host's
  existing active font, style, frame and draw lists are reused. The panel
  never creates a graphics device, swaps buffers, sets up a font atlas,
  dispatches guest input or accesses the host ABI on the render thread.
- Display, Graphics and Audio rows are capabilities reported by E17's host
  (up to 11 settings); unavailable controls aren't fabricated. Host rules
  remain authoritative, including netplay mutation restrictions. A queued
  request is not an applied or persisted setting.
- Mouse, keyboard and gamepad share the same controller. During a pending
  request mouse Check runtime or the Accept binding requests readback;
  restart-required requests require an independently verified provider action.
- The panel is an opt-in frontend component, not a replacement of the game's
  menu or a new downloadable build. Prompt text is dynamically supplied by
  the active input router, not copied console glyph art. Mouse wheel moves
  focus among enabled rows, not free-scrolling through disabled-only pages.
  No original UI visual assets were modified or copied.

## Required integration contract
The authorized provider must forward only the currently active local device
from E19/E15 and call the owner on the host's runtime owner thread:
```cpp
// Lifetime must exceed both callbacks. Construct Owner on the owner thread.
enh::settings::panel::Mailbox mailbox;
enh::settings::panel::Owner owner(mailbox);
// Attach only after host selection, with a live ABI pointer.
if (owner.attach(host)) { /* open panel */ }
// Each actual menu tick:
owner.update(router_delta, monotonic_ms, actual_binding_label);
if (owner.take_close_request()) { /* close existing panel; resync input */ }
// When closing or changing host: owner.detach() on the same thread.
```
Within the host's existing active ImGui window after NewFrame:
```cpp
enh::settings::panel::draw(mailbox);
```
Use a dedicated panel region without parent mouse scrolling
(ImGuiWindowFlags_NoScrollWithMouse) so wheel events are not double-consumed.
Keep host input ownership, frame lifecycle, DPI, cursor visibility, capture
and shutdown with the existing provider. Do not run both stock menu action
dispatch and this panel action dispatch for the same event. Do not construct a
second independent ImGui context or link another copy of ImGui into the game.
The standalone test intentionally owns a separate CPU-only context.
Stock provider currently has a private rendering context and no public custom
panel registration hook; actual authorization/insertion, input routing and
rendering need a provider integration change. E19 is retained, no automatic
provider registration or game modification is performed by E20.

## Upstream references
- Exact recomp-ui source at
  https://github.com/Alexbeav/recomp-ui/tree/11918821052db9d29f741cddce8f70ac43fe5731/src/third_party/imgui
  (Dear ImGui 1.91.9b; MIT license in LICENSE.txt). All test inputs fetched
  from that revision and checked against their Git blobs.
- https://github.com/Alexbeav/recomp-ui/blob/11918821052db9d29f741cddce8f70ac43fe5731/src/consoles/psx/psx_menu_provider_imgui.cpp
  private context and rendering/input entrypoints.
- https://github.com/RetroPortingToolKit/psxrecomp/tree/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/include
  exact host SDK (see E17/E19).
- https://wiki.libsdl.org/SDL3/SDL_GetGamepadButtonLabel
  physical labels (E15/E19 input integration).
No external code pasted into the new files, no additional third-party dependency.

## Reproduction (Windows PowerShell, existing local SDKs)
```powershell
$Runtime = "C:\path\to\psxrecomp\runtime"
$Ui = "C:\path\to\recomp-ui\src"
cmake -S enhancements -B build-panel "-DPSXRECOMP_INCLUDE_DIR=$Runtime/include" "-DRECOMP_UI_IMGUI_DIR=$Ui/third_party/imgui" -DENHANCEMENTS_IMGUI_PANEL_TEST=ON
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
cmake --build build-panel --config Release
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
ctest --test-dir build-panel -C Release -R "enhancements_(settings_panel_imgui|runtime_settings|settings_navigation)_test" --output-on-failure
```
Existing SDKs must be at the exact pinned revisions above. CMake isn't
installed in the execution environment; actual validation used GCC directly.

## Validation
GCC 14.2 strict C++17 (`-Wall -Wextra -Wpedantic -Werror`):
353 checks with exact upstream ImGui core/atlas and mouse event queue, CPU draw
data at 320x240, 640x360, 1280x720, 1920x1080 and 3840x2160; row/tab click,
wheel, Apply/Cancel, mouse and gamepad readback, prompt update, rejected stale
revision, netplay capability switch, worker-thread access rejection, close
and detach. Test host callbacks are fixtures, not a running retail game.
E17 runtime settings: 97 checks. E16 navigation: 41528 checks.
No actual stock provider linkage, GPU frame evaluation, Windows run,
proprietary asset use, retail title or co-op gameplay verified.
Adapter/test translation unit ASan+UBSan: all 353 checks passed (existing upstream
ImGui objects were not instrumented; leak detection disabled in sandbox).
