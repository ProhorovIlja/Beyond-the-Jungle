# Stage 330 — Native soundtrack player

User-requested PC extension accessible from the main menu, styled using verified retail menu artwork, typography, button textures, focus states, transitions and sound effects. Do not substitute demo artwork or a generic desktop media UI.

## Features
Play/pause, stop, previous/next, seek, elapsed/total duration, shuffle without immediate repeats, repeat off/all/current, volume/mute, selectable track list, search, favorites, queue and optional playlists. Keyboard, mouse and controller navigation. Persist preferences locally. Support high-resolution and ultrawide layouts. Optional playback while browsing menus; stop or fade before gameplay so original music triggers remain authoritative. No background service or scheduled task.

## Catalog and audio
Inventory all music on the supplied retail disc, including shell, levels, bosses, cinematics/credits where separable, bonus and alternate tracks where present. Determine actual codec, channel layout, sample rate, track boundaries and loop metadata from assets and executable. Preserve source quality, distinguish music from dialogue and effects, deduplicate identical recordings without discarding distinct arrangements. Use verified titles where available; otherwise clearly labeled descriptive names. Generate catalog locally from user-supplied disc; do not commit proprietary audio. No invented track counts or durations.

## Acceptance
Every verified music entry playable; seek and pause/resume accurate; repeat modes mutually exclusive; shuffle history supports previous; next/previous and end-of-track behavior tested; missing assets handled; volume independent of gameplay preferences; no overlapping menu/game music; settings persistence; original-style visual review and controller focus tests. Optional gapless playback and loop-aware listening subject to codec support. No implementation or tests in this design stage.
