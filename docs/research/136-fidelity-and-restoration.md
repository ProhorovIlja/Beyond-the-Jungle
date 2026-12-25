# Stage 136 — Fidelity and restoration
Research sources:
- https://longplays.org/infusions/longplays/longplays.php?cat_id=21&longplay_id=9338 and https://www.youtube.com/watch?v=YDJhrPyySE4 (3h13m17s; chapter metadata inspected, not full audiovisual playback).
- https://www.gamebits.net/psx/pitfall3/ (1998 review: camera transitions during jumps, depth and difficulty).
- https://www.retrogamesreview.co.uk/2019/04/pitfall-3d-beyond-jungle-ps1-review.html (reported perspective, input delay, sensitive movement).
- https://www.mobygames.com/game/9527/pitfall-3d-beyond-the-jungle/credits/playstation/ (original voice, sound, comic artwork credits).
- https://en.wikipedia.org/wiki/Pitfall_3D%3A_Beyond_the_Jungle (secondary development history; parallel-universe art direction).
- https://github.com/m35/jpsxdec (noncommercial program, STR documentation MIT; XA/STR/TIM candidate, sequenced music unsupported).
- https://github.com/xinntao/Real-ESRGAN (restoration candidate; verify weights/license separately).
- https://github.com/bnnm/vgm-tools/blob/master/docs/FORMATS.md (raw XA/STR sector extraction notes).
Additional candidates, not tested: vgmstream, VGMTrans, FFmpeg, Poly Haven, ambientCG.
Preserve all original levels, bosses, geometry/collision, movement, scripted follow camera, enemies, puzzle rules, dialogue, music, comic artwork, secrets, Atari bonus. Reproduce reported camera/control/collision bugs before correcting; optional assistance separate from classic gameplay. Fixed 60 Hz simulation with original timing adaptation; independent rendering. Enhance materials, lighting, texture resolution, environmental detail and audio without changing silhouette, navigation, palette or hazard cues. Preserve texture alpha/STP semantics, UV alignment, tile seams, original fallback. Decode original audio/video locally, preserve loops, sync, voices and framing; optional restoration, no invented replacement voices. Verify asset provenance and redistribution rights; no proprietary bytes or derived game assets committed. Compare fixed-camera screenshots, gameplay traces, audio loops, and level completion against original before accepting changes. Classic, enhanced and ultimate quality tiers remain targets. No source imported, no full video/audio inspection, no runtime tests, no background tasks. Research is preliminary, not exhaustive.
