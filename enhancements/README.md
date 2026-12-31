# Native enhancement foundations — Stage E01

This is independent original host-side code for use with an existing installed runtime. No game executable, original game code, assets, firmware, generated code, media or levels are included. No changes were made to the tested upstream v0.1.2 or the existing main branch. The existing title's CMake at v0.1.2 disables netplay and has MAX_PLAYERS 1; enabling networking alone does not provide co-op. The exact upstream runtime headers at the recorded pin could not be fetched in this session. No runtime/game adapter has been implemented or verified.

## Components
- `baseline.py`: explicit read-only installed-file fingerprint and comparison; no launching or modifying files. Python 3.10+.
- `core.hpp`: generic host-owned two-player rules with separate health/lives/station charges, duplicate pickup rejection, shared score, bonuses, spectators and respawn/level transitions; no network transport, guest simulation, camera or serialization. Logical IDs must be supplied by an authorized host/adapter, not untrusted peers. No active-game tests. Next-level minimum lives is caller-configured; default starting health/lives and maximum lives are provisional synthetic fixtures. A disconnected player retains state; host migration, event ordering, authentication, resimulation, save transfer and actual reconnect are not implemented. Checkpoint IDs are supplied by caller. Local cosmetic state remains separate.
- Graphics selector: chooses highest passing scale from supplied measured samples, then p99; requires visual, hardware and camera parity. No hardware sampler, benchmark runner, renderer setting writer or automatic changes yet. No upscalers or post effects added.
- Input prompt state and HSV palette model: device switching based on meaningful input, fine/continuous deltas, apply/cancel, favorites. SDL labels, actual UI and model preview still need host adapter; palette favorites are in-memory only.
- `save_store.py`: generic versioned two-slot JSON checkpoint storage, integrity validation, expected revision, recovery and same-directory replacement. Single writer only; not a network protocol; Windows power-loss durability not established, native game saves untouched. If replace succeeds but directory sync fails, reload before retry.
- `playlist.hpp`: generic track order, repeat, shuffle, pause/continue and next/previous, no decoding or playback. Audio resources must be supplied locally by user via an authorized library or existing runtime.

## Executed tests (Linux)
GCC 14.2.0, Python 3.12.16; C++17 core 73 checks, playlist 29 checks; strict compiler warnings, UndefinedBehaviorSanitizer. Python 14 unittest cases. No Windows, original gameplay, P2P, Vulkan, controller or full-campaign verification.

```sh
g++ -std=c++17 -Wall -Wextra -Wpedantic -Werror -O2 enhancements/tests/core_test.cpp -o /tmp/enh-core && /tmp/enh-core
g++ -std=c++17 -Wall -Wextra -Wpedantic -Werror -O2 enhancements/tests/playlist_test.cpp -o /tmp/enh-playlist && /tmp/enh-playlist
python3 -m unittest discover -s enhancements/tests -v
```

CMake target also provided (CMake unavailable in current environment; not run): `cmake -S enhancements -B build/enhancements`, `cmake --build build/enhancements`, `ctest --test-dir build/enhancements --output-on-failure` (add `-C Debug` for multi-config generators).

## Priority order / remaining gates
1. Preserve and qualify the existing installation from user-tested v0.1.2 separately; actual Windows game and original campaign regression remain unverified. Inventory can be run with `python enhancements/baseline.py --root <existing-install-folder> --files <relative-executable> <relative-config>`; redirect output to a private file outside repository. No need to download the existing executable from an unverified source.
2. Adapt generic add-on APIs to supported, authorized framework extension interfaces; verify source pins and licenses. Start with presentation/input/settings, save metadata, then network-compatible independent extensions. No game recreation or import of protected assets.
3. Test two-player rules on original synthetic fixtures and a generic transport harness; actual engine-side player and world integration is a separate task, not certified. Test reliable events, duplicate delivery, lag/loss, reconnect, per-player camera and canonical state. No new transport selected without testing built-in capabilities.
4. Add graphics profiling/adapter, Vulkan vs GL visual parity and device selection. Add actual multi-input UI, autosave trigger, authorized audio playback and optional Discord adapter. Test on Windows and real hardware; do not claim readiness until verified.
5. Release only after build, regression, packaging, security and license checks. No distribution of original game or firmware. No background jobs or scheduled automation.
