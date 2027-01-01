# E15 — native SDL input sampling and private control profiles

Separate input-integration branch based on save-safety (E13); no modifications
to native-coop-integration, main, enhancements-foundation or hud-modern.
No protected game code, assets, firmware or original game executable included.

## Implemented
- SDL2/SDL3 owner-thread adapter for the E05 menu input router. Uses the
  runtime-owned, currently selected live gamepad handle. Reads keyboard,
  mouse, D-pad, face and shoulder buttons, stick directions and trigger
  thresholds; does not open devices, inject guest input, pump events, or
  consume native SDL events. Caller explicitly supplies focus, menu activity,
  desktop input permission and mouse movement for the active window.
- SDL instance ID tracking, reset/release on detach, focus loss or ownership
  change, release-before-reactivate behavior, configurable radial deadzones
  and stick/trigger hysteresis. Both D-pad and stick can map to the same action
  without duplicate press. No arbitrary extra input delay or scheduled polling.
- Actual SDL gamepad family, keyboard-layout key names, SDL3 face-button
  labels where known; SDL2 family-based fallback and generic names for unknown
  device types. Keyboard/mouse and gamepad prompts follow E05 meaningful
  input switching. A disconnected selected controller cannot supply input.
- InputStore persists canonical E05 bindings and integer-percent calibration
  under a private per-profile directory. Strict semantic validation mirrors
  the C++ codec, essential navigation remains mapped on both device classes,
  unknown versions and profile mismatches preserve data. Uses E13 locking
  and two-generation storage. Explicit apply only; no native INI writes.
  Adapter integration converts calibration percentages to doubles / 100 and
  supplies the validated binding profile to replace_profile/calibrate.

## Research and runtime scope
- [Pinned PSXRecomp SDL seam](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/include/psx_sdl.h)
  defaults to SDL3 and retains SDL2 as an option.
- [Pinned native keyboard bindings](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/include/psx_keybinds.h)
  owns guest mappings, separate native gamepad config, per-source suppression,
  and persistence. This host-menu adapter does not replace those mechanisms.
- [SDL2 instance controller type](https://wiki.libsdl.org/SDL2/SDL_GameControllerGetType),
  [attachment](https://wiki.libsdl.org/SDL2/SDL_GameControllerGetAttached),
  [keyboard state](https://wiki.libsdl.org/SDL2/SDL_GetKeyboardState).
- [SDL3 label API](https://wiki.libsdl.org/SDL3/SDL_GetGamepadButtonLabel),
  [layout key conversion](https://wiki.libsdl.org/SDL3/SDL_GetKeyFromScancode).
- Frame sampling after an existing event pump does not guarantee capture of
  a complete press-and-release between frames. Native event provider must
  preserve rapid edges where necessary; this is not a gameplay input timing
  benchmark. Actual mouse hit testing, native control menu integration,
  physical hardware, SDL3 device execution and Windows remain unverified.

## Verification
- Linux SDL2 2.32.4 actual shared library, official matching headers:
  virtual gamepad exercise with strict C++17 warnings/UBSan, 46 checks.
  D-pad+stick overlap, edge detection, trigger mapping, focus, detach,
  calibration and generic labels verified. This is a real SDL virtual input
  device, not physical hardware.
- SDL3 3.2.0 official headers: compile-only contract with strict warnings.
  No SDL3 library/device run. SDK headers are local build inputs, not committed.
- 64 selected Python persistence tests (six added input tests), including
  cross-language mutation parity, stale generation and corruption recovery.
  No actual native settings integration/Windows executable.
- Optional CMake targets for SDL2 virtual gamepad test and SDL3 compile probe.
  CMake not installed in the current environment; compiler commands used.
