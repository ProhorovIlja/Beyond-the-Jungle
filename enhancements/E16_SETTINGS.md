# E16 — capability-driven settings navigation (2027-01-01)

Base: input-integration, a2a16a9b62770107b7b5b062b683e0709251d6e6.
Separate branch; no changes to main, native-coop-integration or existing
guest menu assets/code. Prior public host ABI (runtime_menu_bridge.hpp) exposes
video, volume, state and binding reload; it does not expose a game menu renderer.
Camera comfort requires qualified effects samples and a pose validator.
Do not present unsupported controls as functional.

## Implemented
- C++17 Navigator consumes the existing input::Delta/Router; no new event loop.
- Variable-width tab strip; active page always visible, overflow flags at each
  edge, tabs reposition in both directions, localization width/resize supported.
  Caller reserves space for edge controls before passing available width; an
  oversized tab is clipped to viewport and renderer must ellipsize text.
- Stable IDs, per-page focus/scroll memory, hidden tab click rejection, disabled
  rows skipped, keyboard/mouse/digital/analog navigation, optional wrap (off
  by default), no repeat on accept/back/page buttons.
- Mouse click selection uses the same IDs and returns the same semantic intent
  as keyboard/controller. The existing profile supplies actual binding labels.
- Reconfiguration rejects invalid/duplicate IDs and preserves active selection
  when possible. Only enabled, currently visible rows can emit click intents.

## Runtime integration contract
1. Runtime provider supplies available pages/rows and measured widths using its
   authorized locally available font. No proprietary assets are bundled.
2. Suggested page IDs: Display, Graphics, Controls, Camera, Audio, Accessibility,
   HUD, Network (only genuinely supported options). Music Player is separate
   and contains music only from authorized local resources.
3. On menu entry or focus/device changes: resync existing Router and Navigator;
   route the same owner-thread action stream into Navigator::update. Reserve
   gameplay input while settings is open. Do not pause or change netplay rules
   from this local UI. Existing runtime remains authoritative.
4. Draw View.tabs with left/right overflow affordances, active indication and
   visible rows only. Mouse uses click_tab/click_row; keyboard/pad uses delta.
   PageUp/PageDown and shoulder buttons follow existing remappable profile.
5. Apply returned Request only through a validated capability/action registry.
   Host video/state calls may return queued/restart/refused, not success.
   Render the actual readback state; don't invent a successful apply.
6. Render local menu motion optionally; instant transitions are always supported.
   No renderer, font, asset, or guest menu injection added in E16.

## Sources
- Microsoft Xbox Accessibility Guideline 112, consistent focus/digital navigation:
  https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/112
- W3C APG Tabs pattern, active panel and keyboard navigation:
  https://www.w3.org/WAI/ARIA/apg/patterns/tabs/
- SDL3 3.2 button labels (existing E15 adapter):
  https://wiki.libsdl.org/SDL3/SDL_GetGamepadButtonLabel
References only; code independently written, no third-party implementation imported.

## Test evidence
GCC 14.2.0, C++17, -Wall -Wextra -Wpedantic -Werror:
41,528 assertions passed, including 450 viewport widths, all five fixture
tab selections, overflow, disabled rows, input Router integration, profile
prompt family, invalid reconfiguration, mouse hit testing and focus restore.
AddressSanitizer + UndefinedBehaviorSanitizer also passed 41,528 assertions
with leak detection disabled (container ptrace limitation). CMake unavailable
in this container; the CMake test target is registered but not executed here.
No Windows binary, rendered menu, retail campaign or actual netplay verified.

Standalone PowerShell (from repository root, with g++ on PATH):
```powershell
g++ -std=c++17 -Wall -Wextra -Wpedantic -Werror -Ienhancements enhancements/tests/settings_navigation_test.cpp -o settings-navigation-test.exe
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
.\settings-navigation-test.exe
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
```
