# Stage 002: initial feasibility research

## Candidate baseline
- https://github.com/RetroPortingToolKit/psxrecomp — first candidate for a native CPU baseline; C translation, OpenBIOS, overlay handling and SDL3. Interpreter fallback must be measured, not described as fully native.
- https://github.com/PS1Recomp/ps1-recomp — alternative C++ translator with analyzer and PsyQ signature detection.
- https://github.com/BlackLabelHQ/RecompOne — C# alternative; upstream rejects AI-generated PRs; respect that policy.
- https://github.com/grumpycoders/pcsx-redux — reference debugging candidate.
- https://www.psxdatacenter.com/games/U/P/SLUS-00254.html — expected US serial SLUS-00254, not yet verified against supplied bytes.

No upstream revision or license has been approved yet. No Pitfall-specific compatibility is established.

## Architecture gate
First boot the original game via a recompiled CPU baseline. Measure overlays, GPU/GTE, SPU, CD and timing dependencies. Preserve reference behavior. A Godot/Rust renderer requires access to scene geometry before PS1 projection; GPU command translation alone does not provide modern materials or motion vectors. Keep the compatibility baseline separate from the enhanced renderer. No mandatory DLSS, frame generation or DirectStorage.

## Input blocker
Drive metadata is available but the library mount path is ambiguous across two connected accounts. No disc bytes have been inspected. Use a local audit if binary materialization remains unavailable.
