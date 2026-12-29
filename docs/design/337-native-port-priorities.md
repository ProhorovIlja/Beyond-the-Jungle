# Stage 337 — Native port priority reset

User directs development to finish the native PC port before optional enhancements. This supersedes optional-feature sequencing in earlier design notes. Preserve all prior research and code, but defer standalone soundtrack player, enhanced graphics and nonessential modern settings until the core game is playable from beginning to end.

## Immediate milestone
A native Rust/Godot executable loading the first retail level with original geometry, character assets, retail movement and animation, collision, camera, traversal, combat, interactive objects and progression. Diagnostic movement and isolated parsers do not satisfy this milestone. Audit current repository and reproduce tests before claiming functionality; prior research claims are not substitutes for fresh evidence.

## Subsequent milestones
Complete all retail levels and bosses, original HUD/menu/save/checkpoint behavior, original gameplay audio and cinematics, then start-to-finish playtesting. Original audio decoding is in scope only where required for retail gameplay. Optional music player and enhanced presentation remain planned, not canceled.

No scheduled/background work. No proprietary assets committed. Instant-first. This commit changes priorities only; no implementation or runtime validation performed.
