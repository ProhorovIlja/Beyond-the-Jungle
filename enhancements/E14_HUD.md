# E14 — modern gameplay HUD and Music Player naming

Independent original renderer-neutral layout, on a separate hud-modern branch.
No copyrighted graphics, screenshots, music, game levels or game code included.

## What the actual game displays
The existing PS1 title has separate health and extra lives, a score, and
switchable power-ups. The user's requested positions are the design brief:
score top center, boot/lives top right, bombs/power-up bottom left.
The PSX DataCenter controls and GameFAQs walkthrough confirm a health display
action and separate power-up selection/use. A secondary article describes
multiple power-up types; not all are bombs. No exact native offsets, maximum
counts or game-state mappings have been inferred from those sources.

## Layout
- Top center: score; use a single team total in two-player mode.
- Top left: local health, a horizontal solid red bar and numerical percentage.
  The partner has a second independent bar below; dead, disconnected or
  respawning players receive explicit status text instead of a misleading bar.
- Top right: extra lives per player (not HP); an original geometric boot mark
  made from three rectangles, plus a literal lives value and seat identity.
- Bottom left: currently selected power-up and its verified count if applicable.
  Zero is rendered as zero. A verified empty selection is not an unknown
  inventory snapshot. Unverified inventory prevents full native HUD replacement.
- Bottom right: optional FPS, frame time, path-aware ping. Low-priority
  diagnostics may disappear at restricted dimensions; no fake self ping.
- Existing E08 nameplates retain selected name/ping/lives modes and are
  rejected if they overlap the corner groups or are outside the current view.
- Single-player only renders the local player's information. Co-op groups use
  “You” and “Partner” to avoid confusion; local view always first.
- Original opaque charcoal panels, warm score accent, off-white readable
  labels; no copied Elden Ring or Fighting Force 2 artwork or specific HUD.
  Text sizes derive from 26 px at 1080p and existing scale preference.
  A separate score row handles narrow viewports/large text. If critical
  elements can't fit, return an empty unqualified layout and keep native HUD.
- Music Player is the canonical menu label in local_audio.hpp. It is not
  automatically added to the existing game menu.

## Sources
- [PSX DataCenter controls](https://psxdatacenter.com/games/P/P/SLES-00481.html)
- [GameFAQs walkthrough](https://gamefaqs.gamespot.com/ps/198296-pitfall-3d-beyond-the-jungle/faqs/53345)
- [Discussion of power-up types](https://bonsaitreehouse.medium.com/ludonarrative-style-and-pitfall-f29545718ce1)
- [Xbox accessibility text size/contrast](https://learn.microsoft.com/en-us/gaming/accessibility/accessibility-feature-tags)
- [Xbox accessibility contrast guideline](https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/102)
- [Pinned runtime HUD API](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/include/host_overlay.h):
  the existing game HUD callback is OpenGL-only. Vulkan and SDL do not invoke
  it. The renderer must own GL state, registration lifetime, font metrics and
  drawable coordinates. Do not remove the native HUD until all required game
  fields and the active renderer are qualified.

## Verification
Linux GCC C++17 strict warnings and UBSan: 1,573 checks including 4:3, 16:9,
ultrawide and 4K, four HUD scales, offset viewports, independent health/lives,
power-up count including zero, missing data fallback, boot geometry, label
collision, peer RTT and single-player filtering. Tests use synthetic inputs
and font metrics; actual font rasterization, visual contrast measurement on
target systems, game data, native HUD suppression, Windows and Vulkan
presentation remain unverified. No new playable executable.

```sh
g++ -std=c++17 -Wall -Wextra -Wpedantic -Werror -fsanitize=undefined \
  enhancements/tests/modern_hud_test.cpp -o /tmp/enh-modern-hud
/tmp/enh-modern-hud
```
