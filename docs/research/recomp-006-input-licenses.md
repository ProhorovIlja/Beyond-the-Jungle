# Research 006 — controller compatibility and licensing
2026-12-31. Verified public sources:
https://github.com/libsdl-org/SDL/blob/main/include/SDL3/SDL_gamepad.h
https://wiki.libsdl.org/SDL3/SDL_AddGamepadMapping
https://wiki.libsdl.org/SDL3/SDL_SetGamepadMapping
https://github.com/RetroPortingToolKit/psxrecomp
https://github.com/mstan/psxrecomp/blob/master/LICENSE

SDL 3.2+ provides device enumeration (SDL_GetGamepads), per-instance mappings, GUID-based mapping database and runtime mapping updates. Windows XInput mapping is supported. Use SDL_OpenGamepad and free returned mapping strings/arrays with SDL_free. Distinguish device instance IDs from persistent GUIDs; identical devices can share GUIDs. Proposed action-level bindings separate gameplay from UI, support keyboard/mouse alongside pad, per-stick deadzones, analog/digital original control modes, hotplug and reconnect. Test unsupported controllers and custom mapping import; do not promise every device works. Preserve stock input behavior and keep UI input outside canonical netplay simulation.
PSXRecomp public predecessor license is PolyForm Noncommercial 1.0.0. Noncommercial distribution and modifications are permitted subject to terms; do not assume MIT or commercial rights. Verify exact pinned upstream, title kit and each dependency license before redistribution; retain notices and do not bundle retail disc/BIOS. No source implementation. ImGui and audio decoder search did not return sufficient evidence in this pass; leave those candidates unverified.