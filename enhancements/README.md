# Native enhancement foundations — Stage E01

This is independent original host-side code for use with an existing installed runtime. No game executable, original game code, assets, firmware, generated code, media or levels are included. No changes were made to the tested upstream v0.1.2 or the existing main branch. The existing title's CMake at v0.1.2 disables netplay and has MAX_PLAYERS 1; enabling networking alone does not provide co-op. The runtime configuration schema, player-settings documentation, and player_settings.h were fetched at exact framework pin 2bd04c41b43ff561c164bbf2810fd2eb58c5f570 from RetroPortingToolKit/psxrecomp. The initial fetch from mstan/psxrecomp failed. No runtime/game adapter has been implemented or verified.

## Components
- `baseline.py`: explicit read-only installed-file fingerprint and comparison; no launching or modifying files. Python 3.10+.
- `core.hpp`: generic host-owned two-player rules with separate health/lives/station charges, duplicate pickup rejection, shared score, bonuses, spectators and respawn/level transitions; no network transport, guest simulation, camera or serialization. Logical IDs must be supplied by an authorized host/adapter, not untrusted peers. No active-game tests. Next-level minimum lives is caller-configured; default starting health/lives and maximum lives are provisional synthetic fixtures. A disconnected player retains state; host migration, event ordering, authentication, resimulation, save transfer and actual reconnect are not implemented. Checkpoint IDs are supplied by caller. Local cosmetic state remains separate.
- `graphics_profile.py`: writes a separate settings candidate using audited runtime video keys. Requires Python 3.11+, explicit renderer/scale and explicit Vulkan validation acknowledgment. Original settings, disc paths, bindings and other non-target settings remain untouched. Does not benchmark, enable Vulkan in the title or change unverified VSync/frame-generation keys. Test in a private separate installation.
- Graphics selector: chooses highest passing scale from supplied measured samples, then p99; requires visual, hardware and camera parity. No hardware sampler, benchmark runner, renderer setting writer or automatic changes yet. No upscalers or post effects added.
- Input prompt state and HSV palette model: device switching based on meaningful input, fine/continuous deltas, apply/cancel, favorites. SDL labels, actual UI and model preview still need host adapter; palette favorites are in-memory only.
- `save_store.py`: generic versioned two-slot JSON checkpoint storage, integrity validation, expected revision, recovery and same-directory replacement. Single writer only; not a network protocol; Windows power-loss durability not established, native game saves untouched. If replace succeeds but directory sync fails, reload before retry.
- `playlist.hpp`: generic track order, repeat, shuffle, pause/continue and next/previous, no decoding or playback. Audio resources must be supplied locally by user via an authorized library or existing runtime.

## Executed tests (Linux)
GCC 14.2.0, Python 3.12.16; C++17 core 73 checks, playlist 29 checks; strict compiler warnings, UndefinedBehaviorSanitizer. Python 20 unittest cases. No Windows, original gameplay, P2P, Vulkan, controller or full-campaign verification.

```sh
g++ -std=c++17 -Wall -Wextra -Wpedantic -Werror -O2 enhancements/tests/core_test.cpp -o /tmp/enh-core && /tmp/enh-core
g++ -std=c++17 -Wall -Wextra -Wpedantic -Werror -O2 enhancements/tests/playlist_test.cpp -o /tmp/enh-playlist && /tmp/enh-playlist
python3 -m unittest discover -s enhancements/tests -v
```

CMake target also provided (CMake unavailable in current environment; not run): `cmake -S enhancements -B build/enhancements`, `cmake --build build/enhancements`, `ctest --test-dir build/enhancements --output-on-failure` (add `-C Debug` for multi-config generators).

## Graphics candidate example (PowerShell)

```powershell
python .\enhancements\graphics_profile.py --settings "C:\Games\Recomp\settings.toml" --output "C:\Games\Recomp\settings.candidate.toml" --profile quality --renderer opengl --scale 4
```

Example paths and scale are illustrative, not your actual installation or a measured recommendation. Output contains your original local settings including private paths; do not commit it. The original file is untouched. Check the candidate and test only in a separate install with an existing backup. Exact pin references: [config schema](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/docs/config_schema.md), [player settings](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/docs/PLAYER_SETTINGS.md), [validator](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/recompiler/src/player_settings.h).

## Priority order / remaining gates
1. Preserve and qualify the existing installation from user-tested v0.1.2 separately; actual Windows game and original campaign regression remain unverified. Inventory can be run with `python enhancements/baseline.py --root <existing-install-folder> --files <relative-executable> <relative-config>`; redirect output to a private file outside repository. No need to download the existing executable from an unverified source.
2. Adapt generic add-on APIs to supported, authorized framework extension interfaces; verify source pins and licenses. Start with presentation/input/settings, save metadata, then network-compatible independent extensions. No game recreation or import of protected assets.
3. Test two-player rules on original synthetic fixtures and a generic transport harness; actual engine-side player and world integration is a separate task, not certified. Test reliable events, duplicate delivery, lag/loss, reconnect, per-player camera and canonical state. No new transport selected without testing built-in capabilities.
4. Add graphics profiling/adapter, Vulkan vs GL visual parity and device selection. Add actual multi-input UI, autosave trigger, authorized audio playback and optional Discord adapter. Test on Windows and real hardware; do not claim readiness until verified.
5. Release only after build, regression, packaging, security and license checks. No distribution of original game or firmware. No background jobs or scheduled automation.

## Stage E02

See [E02.md](E02.md) for the runtime ABI bridge, benchmark analysis and hardware inventory.

## Stage E03

See [E03.md](E03.md) for standalone authority/replica snapshots, revision and epoch
validation, recovery, loopback process tests and remaining integration boundaries.
The E01 statement about missing serialization is superseded for the generic rule
model only; actual runtime integration and durable checkpoint recovery remain open.

## Stage E04

See [E04.md](E04.md) for private two-generation campaign metadata, event-driven
save requests, compatibility guards and C++/Python cross-process disk recovery.
This persists E03's generic rules only, not actual game progress or native
savestates; no in-game save trigger or network save synchronization is wired.

## Stage E05

See [E05.md](E05.md) for standalone menu action routing, rebinding, physical
device prompt labels, stick deadzones, D-pad, profile codec and guarded native
binding-reload callback. The real runtime's existing gameplay mapping remains
owned by the original provider; SDL event and visible-menu integration pending.

## Stage E06

See [E06.md](E06.md) for the visual hue ring and saturation/brightness field,
renderer-neutral raster, controller navigation, draft/apply/cancel, supported
slot gating and independent personal color profile persistence. No original
game models or textures modified; material and visible provider integration
remain open.

## Stage E07

See [E07.md](E07.md) for two-seat menu presence, host proposal/dual readiness,
shared boundary pause/resume, results autosave and transition gates,
reconnect invalidation, and public view snapshot replication. The actual
runtime's online pause is refused by the existing menu API; no game menu or
animation implementation, real network transport or runtime pause wired.

## Stage E08

See [E08.md](E08.md) for renderer-neutral HUD composition, independent nameplate
modes, accurate source-tagged FPS/RTT, overlap-safe placement, render-thread
snapshot publication and personal HUD settings. Synthetic view only; no
actual original game HUD, gameplay network telemetry or Vulkan hook wired.

## Stage E09

See [E09.md](E09.md) for native local PCM WAVE playback, sample-cursor player,
capability-aware mix, real optional SDL2 device queue/controller, per-user
audio preferences and existing native mixed-volume callback. Soundtrack assets,
actual game menu and separate native game stems not integrated. No protected
music fetched or included.

## Stage E10

See [E10.md](E10.md) for per-view camera comfort filtering and measurement-qualified
graphics recommendations, with guarded two-phase menu ABI requests. Vulkan is
not presumed faster or HUD-compatible. Legacy candidate settings are not proof
of active runtime settings. Actual camera hooks, preferences UI/persistence and
Windows measurement/visual qualification remain open.

## Stage E11

See [E11.md](E11.md) for a strict application control-intent protocol,
authenticated-transport adapter contract, reconnect generation and baseline
gates, cached accept/reject replies and reproducible delivery-fault tests.
No internet transport, actual runtime pause or in-game co-op wired.

## Stage E12

See [E12.md](E12.md) for passive path-aware RTT/variation and finalized loss
diagnostics, lifecycle labels, and a read-only native netplay telemetry ABI
adapter. No extra input delay, timers or probes introduced; actual transport
metrics and HUD integration remain unverified.
