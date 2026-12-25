# Premium PC edition requirements
User-approved direction, implementation pending.
- Preserve original character-follow camera and gameplay camera behavior; player-controlled zoom only, free camera reserved for photo mode or development tools. Photo mode: movement, rotation, FOV, focus, exposure, filters, HUD hiding, high-resolution screenshots.
- Native PC graphics: evaluate DX12, DLSS, FSR (interpreting user's FAR as FSR), XeSS, Reflex, DirectStorage, frame generation, HDR, ultrawide, VRR, optional ray tracing, modern materials, terrain, water, shadows and effects. SDK, license, OS and hardware compatibility gates; no mandatory vendor features. Decouple render rate from original simulation.
- Original appearance preset; configurable clothing, hair, skin, pickaxe, whip and bomb effects. Cosmetic only, save and replicate appearance.
- Free assets only after license/provenance and art-direction review; preserve original geometry, collision and recognizable level design.
- Two-player P2P host-authoritative co-op, drop-in/out, shared campaign progress, independent health, healing availability and cameras. Define guest save semantics before implementation. Verify original destructible platform reset behavior; add safe co-op traversal restoration only as needed, avoid duplicated rewards and puzzle exploits. Synchronize enemies, puzzles, bosses and checkpoints. Test reconnect, disconnect, latency and softlocks.
- Manual saves, multiple slots, in-game checkpoint autosaves, versioned atomic saves. No external scheduled jobs.
- Integrated settings tabs: display, graphics, controls, audio, co-op, gameplay, accessibility. Fully remappable keyboard/mouse and gamepad controls, deadzones, sensitivity, prompts, vibration, conflict handling and reset defaults.
- Performance target Ryzen 5 5600 / RTX 4070 12GB / 32GB RAM / Windows 10 Enterprise; verify SDK support, measure before setting FPS promises.
- Sequence: original boot and gameplay fidelity, native rendering/input/save foundations, enhanced graphics and photo mode, then co-op and expanded cosmetics. No claim of implementation or compatibility until tested.
