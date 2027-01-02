# Project state — Stage 060

Diagnostic asset pipeline and Godot scene viewer source exist. Prior research reports document disc extraction, PFM/TIM/TEX/EXP analysis and candidate object placements. Reported coverage: 1161/1181 main-level meshes, 26993/27476 textured polygons, 5026/5114 candidate placements with geometry. These historical measurements were not rerun in Stage 060.

Stage 060: viewer.gd now invokes scene_assembler.gd when assets/scene.json exists, with orbit, zoom and WASD panning. Single mesh fallback retained. Godot import, script compilation and rendering remain unverified. Coordinate scale, axes and rotation order are experimental. No playable native build, terrain collision or Rust integration yet.

Next gate: reproducible local scene preparation, then Godot runtime smoke test before further rendering feature development. Keep original assets outside Git. No scheduled or background tasks. Instant-first development; reserve Codex for genuinely difficult tasks.

## Stage 100 — verified integration milestone
All 15 pipeline modules match recorded Git blob hashes. Exact combined prepare_scene CLI passed all eleven main levels: 5114 placements, 5026 with geometry, 1161 mesh resources, 28581 object faces, 202752 terrain faces. 483 unresolved textured triangles and 88 placements without geometry remain. Godot runtime and visual fidelity not verified; no playable build. See docs/research/100-combined-pipeline.md.

## Stage 199 — native scene loader source
Native Rust tick core and experimental Godot adapter/harness exist but have not been compiled here. Added standalone native/game/level_loader.gd for diagnostic GLB loading with SHA256 checks and reusable instances. Executed independent Python checks against private Stage 198 manifest and Stage 197 model files: 68 matching checksums, 166 unique slots with resolved model references and four-component raw transforms. Loader itself not executed or wired into main.gd; terrain not integrated, coordinates unverified. Godot and Cargo absent from PATH. Next package assets, wire loader and camera, and execute engine smoke test when available. No proprietary assets committed. No playable native build yet.

## Stage 200 — diagnostic preview wiring (source only)
Native main.gd now loads a diagnostic level via --level-dir=<directory>, provides a movable camera and directional light, and keeps preview independent of the optional Rust session. Simulation remains disabled when extension is absent. Commit 811cc5491d4cd36871deecc87eaa5bd978045193. Godot compilation and rendering not executed; terrain and original transform verification remain pending. No proprietary assets added. Next validate packaged Level 01 assets and integrate terrain with explicit checksum and coordinate convention.

## Stage 201 — terrain integration (source only)
Optional scene.json terrain entry: {"file":"terrain.glb","sha256":"<64-character SHA256>"}. Loader checks hash and GLTF import before attaching staged scene; terrain uses existing experimental 1/256 raw scale. Older object-only manifests remain supported. Reference: https://docs.godotengine.org/en/stable/classes/class_gltfdocument.html. Stage 194 recorded 18432 terrain faces; not rerun here. Commit 53264d0d474586f13c632c77d8159bfcfb2830f1. No engine execution, collision certification or original coordinate verification. Next package private terrain and object assets and run smoke test. No proprietary assets committed.

## Stage 202 — native package CLI (source only)
Added tools/package_native_level.py (Python 3.11+) to assemble existing private manifest, model GLBs and optional terrain GLB into a new output directory. Checks model hashes, IDs, filenames, placement references and slot uniqueness; generates terrain hash and stages output before rename. Commit eec4b7cf5d1e80d801962bfdfc4872d09aaa9bfa. Not executed against real or synthetic assets in this stage. Use ignored private/ output. Next execute packaging tests and Godot smoke test. No proprietary assets committed.

## Stage 203 — synthetic packaging regression execution
Python 3.13.5: eight unittest cases passed in 0.062 seconds against a local reproduction of the committed package function (not a byte-identical checkout). Covered objects, terrain, invalid hash, duplicate asset, duplicate slot, unresolved model, path traversal and existing output. Synthetic byte fixtures, not valid GLBs; no rendering or original assets tested. Godot, Cargo and rustc not found on PATH. Next retain tests in repo and acquire compatible engine for smoke test. No proprietary assets committed.

## Stage 205 — Linux Godot runtime activation
User-supplied standard Godot Linux x86-64 ZIP extracted locally. `--headless --version` returned 4.8.stable.official.6b1d9928d. Independent minimal SceneTree script instantiated Node3D, GLTFDocument and GLTFState and printed BTJ_ENGINE_SMOKE_OK; exit 0. Root execution warning observed; graphics/audio not validated. Local Stage 203 synthetic suite rerun: 8/8 in 0.036s (not exact committed Stage 204 suite). No original assets or binaries committed. Actual repository scene and Rust adapter not yet executed. Next: exact project scene and valid synthetic GLB smoke test.

## Stage 206 — synthetic GLB runtime smoke
Godot 4.8 headless: valid synthetic box GLBs generated with trimesh for object and terrain; manifest hashes verified by loader. Smoke script asserted successful load, two staged children, terrain metadata and raw position [256,0,0] -> [1,0,0]; BTJ_GLB_SMOKE_OK, exit 0. Local main scene also ran for 10 frames with fixture argument, exit 0, no script errors. Local source copies reconstructed from repository text; original assets, visual rendering, collision and Rust not validated. Root warning only. Next: retain smoke harness and test original level resources.

## Stage 207 — loader rejection regression
Executed Godot 4.8 headless regression with valid synthetic object/terrain and two copies with invalid object or terrain SHA-256. BTJ_REGRESSION_OK, exit 0. Existing staged scene remained attached and no additional scene was attached on either rejection. All four project source Git blob hashes matched repository. Harness retained in native/game/tests/loader_regression.gd (fe19a139). Requires three fixture directory arguments: valid, bad object hash, bad terrain hash. Original level loading remains pending; synthetic fixtures only. Next retain fixture generator and obtain original level data.

## Stage 208 — original disc recovered and verified
Three private Drive parts retrieved and concatenated locally: 549601248 bytes, SHA-256 fbe948f0377674b9b2322b5679674d5d13ce36fc7a33738843bafdb63aeebc25 (matches Stage 194). CUE confirms MODE2/2352; 233674 sectors, ISO PVD CD001 verified. ISO directory traversal located and extracted all eleven GENERAL/GROUND.BIN files using 2048-byte payloads at sector offset 24. Ten are 175680 bytes; level 04 is 92448 bytes. Level 01 SHA-256 28c5273707dd57e32370e2357c762dfa67e78fe09467ed7134676a8b4d3979b2. Extraction only, no mesh decoding or original-level Godot execution in this stage. No private assets or Drive links committed. Next decode terrain and test in Godot.

## Stage 209 — original terrain GLB import
Executed local equivalent of ground_archive/ground_topology/ground_obj using the Level 01 candidate topology and indexing for all eleven original archives. Each GLB roundtrip preserved 18432 triangles and bounds; total 202752 triangles, 396 blocks. Godot 4.8 headless local level_loader.gd loaded all eleven terrain-only manifests with terrain_loaded metadata true, exit 0. Level 01 bounds match Stage 194; Level 07 minimum X -50064 differs from nominal -49152. No visual, texture, original coordinate, winding or collision certification; topology generalized provisionally. No proprietary files committed. Next collision diagnostics and original object integration.

## Stage 210 — terrain collision diagnostic
Executed Godot 4.8 headless collision smoke against all eleven Stage 209 terrain-only packages. MeshInstance3D.create_trimesh_collision, two physics frames, 25 vertical rays per level at X/Z {-120,-60,0,60,120}, Y 500 to -500. All eleven returned 25/25, total 275/275; BTJ_COLLISION_OK, exit 0. Root warning. Harness retained in native/game/tests/collision_smoke.gd with additional empty-argument guard not rerun. No gameplay collision fidelity, normals, slopes, seams or player movement certified. No production loader changes. Next integrate original objects and terrain-only collision option.

## Stage 211 — opt-in production terrain collision (implementation only)
Added optional terrain_collision bool to load_level, default false; generates trimesh collision only for non-null terrain meshes in staged terrain subtree. Main preview accepts --terrain-collision. Commits 9b71af77 and 7c441325. New implementation not runtime-tested in this stage; Stage 210 diagnostic is not evidence of this exact path. Original object integration remains pending. Next test production path with terrain-only and mixed packages, verify no object collision and no regression in default mode.

## Stage 212–213 — production collision regression
Reran local Godot 4.8 production_smoke.gd and mixed_smoke.gd: 11 terrain packages, 275/275 rays; mixed synthetic fixture produced zero object bodies in both modes and terrain bodies 0/1. Both exited 0. Added native/game/tests/production_collision.gd (ad9d290), executed identical local script against eleven packages, 275/275, exit 0. Engine root warning only. No original object integration or player controller yet. Next original object extraction and experimental character controller. No proprietary assets committed.

## Stage 226 — external recomp reference and verified input
External reference: https://github.com/alexbeavs-ps1-ports/pitfall-3d-beyond-the-jungle-recomp ; README blob 1fb511ffe5cd6591de95495aa0102fb181cbc8cf; game.toml blob 702c90f7ff55ec37da3f01d36a9ba21c85e7ece4. Version 0.1.1, no recorded play testing, pins b55dd4415 / cba15e9. PolyForm Noncommercial 1.0.0; reference only, no imported code. Retain Godot + Rust. Actual container Python streaming hash of three local disc fragments: 549601248 bytes, MD5 431ec433e3414a68a88ad2ddc8433c18, SHA1 0a9d92233b45cdca15827514ed74d482e265670a, CRC32 85185805; all match external configuration. SHA256 fbe948f0377674b9b2322b5679674d5d13ce36fc7a33738843bafdb63aeebc25. Executable SLUS_002.54, load 0x80080000, entry 0x8008DB88, text size 0x13800 (external metadata, not yet independently checked). Container Git clone blocked by DNS; GitHub connector reads work. Local Godot binary and diagnostic files exist, but prior reported physics results are not certified by this stage; reproduce exact-source tests before relying on them. No proprietary files committed. No background work.

## Stage 227 — evidenced toolchain smoke
Container x86_64, 30 GB free before installation. Executed Godot 4.8.stable.official.6b1d9928d from supplied ZIP, Java 21.0.12.1, CMake 3.31.6, Ninja 1.12.1, Clang 17.0.0. Streamed original three disc fragments: size 549601248, MD5 431ec433e3414a68a88ad2ddc8433c18, SHA1 0a9d92233b45cdca15827514ed74d482e265670a, SHA256 fbe948f0377674b9b2322b5679674d5d13ce36fc7a33738843bafdb63aeebc25, CRC32 85185805. Retrieved Rust archive from Drive, extracted and installed rustc/cargo/std, versions 1.97.1; compiled and executed standalone assertion program, BTJ_RUST_SMOKE_OK. Project core not yet compiled. PS1 Ghidra loader ZIP integrity passed unzip -t. Ghidra distribution retrieval rejected HTTP 413: 422385730 exceeds 268435456 byte limit. Need split archive or alternate supported transfer. Earlier physics results remain unverified. No proprietary inputs committed.

## Stage 228 — exact-source Rust build and original executable extraction
Actual container execution: reconstructed native/Cargo.toml and native/src/lib.rs from connector text; git hash-object matched fe01096e762340efecb9cceccb4af3d064252e76 and 4bd74bd78498728a76d5949dadd1437d077d63ae respectively. Rust 1.97.1 cargo test --offline: 4 passed, 0 failed; cargo build --release --offline succeeded. Adapter not built; godot =0.5.6 dependency not yet resolved. Actual Python ISO9660 Mode2/Form1 read across three local disc fragments extracted SLUS_002.54; LBA 217337, 81920 bytes, SHA256 eae4aab54e807b4e942fe3dd64bb3920c0a5b661a25fc79d3ea1a988700e0774. PS-X EXE header PC 0x8008db88, GP 0, load 0x80080000, text size 0x13800, stack 0x801ffff0; matches external game.toml. Original executable retained locally only. No gameplay timing or physics validation claimed. No background work.

## Stage 231 — candidate scanner consolidation
Container inspection and actual rerun: cargo test --offline 4 passed; Python unittest discovery 3 passed. Local SLUS_002.54 SHA256 eae4aab54e807b4e942fe3dd64bb3920c0a5b661a25fc79d3ea1a988700e0774. Scanner rerun: 209 internal targets / 665 sites, 40 external targets / 42 sites. Raw JAL scan only, not verified function boundaries. Scanner and synthetic tests committed separately. No proprietary executable or generated call report committed. Earlier terrain physics claims remain unverified.

## Stage 233 — verified control-flow classification
Actual container commands: Python unittest discovery in tools passed 8 tests; cargo test --offline --manifest-path native/Cargo.toml passed 4 tests. Local SLUS_002.54 SHA256 eae4aab54e807b4e942fe3dd64bb3920c0a5b661a25fc79d3ea1a988700e0774. Entry-rooted scan: 7789 addresses including delay slots, 1280 delay slots, 451 direct call sites, 212 indirect/exception sites classified as 150 JR $ra return candidates, 35 JALR candidates, 24 other JR candidates, 3 exceptions; zero outside-payload targets. Static heuristic only, not runtime proof; indirect targets and overlays unresolved. Committed flow analyzer and tests; GitHub readback blob hashes match tested local files e93186d14ee0b265bc5a7dc24c15e3292744135b and ea729d76bc55108df994b83a05695ca47aa233b8. Earlier terrain physics claims remain unverified. No proprietary inputs committed.

## Stage 255 — native input core
Added platform-independent InputTracker with held/pressed/released masks sampled per simulation tick. Actual local cargo test --offline: 6 passed; cargo build --release --offline: success. Input module blob 359653804ad2db6645381514f2301ef114d5df6f; lib blob bfed353bde6f67dcf9bedde29f881851af49fd22. Original action mappings and Godot adapter integration remain pending. Reference emulators are development tools only, never shipping dependencies.

## Stage 256 — simulation input integration
Simulation owns input tracker and last frame; step_with_input samples once per tick, step retains held mask. Actual local cargo test --offline: 7 passed; cargo build --release --offline: success. Tested blobs match GitHub: lib.rs aee3a7629b438ef97e4b3bb268c54a858cc94179, input.rs 1a8897a1de41515bcd4f985108fb57f135a28c3e. Godot adapter not yet wired or compiled; original action mappings and timing remain unverified.

## Stage 303 — optional animated player visual (source only)
Main preview accepts --harry-dir=<private directory> alongside --player-preview and --level-dir. Expects attachments.json, mesh_0.glb through mesh_14.glb, ANIMATIO.ANM. Uses separate native animation session, clip zero, provisional 15 Hz cadence, 1/256 scale and PI Z rotation. Capsule collider unchanged; visual capsule fallback on asset or extension failure. Source committed; engine execution not performed in this stage. Original movement, clip mapping, scale, foot alignment and cadence unverified. Earlier reported runtime results require independent reproduction before certification. No proprietary assets committed.

## Stage 322 — controller decoder correction
Rechecked original Level 01 instructions 0x8004e9e4–0x8004ea34. Secondary buffer +2 maps to bits 16–23, +3 to bits 24–31, unlike primary order. Corrected decoder and test expectations. Local rustc test run: 38 passed, zero failed; corrected decoder blob 02047d54e859c07c9d0a1c780cf11f3ac8d52f81. Other local modules not individually compared to remote. No Godot integration or physical button mapping verified.

## Campaign progression foundation — synthetic verification (2026-12-29)
Added content-independent Godot campaign session (`native/game/campaign_session.gd`) with ordered stage IDs, checkpoint tracking, transactional stage/ending transitions, stale-ticket rejection, and versioned save snapshots. Stage IDs and completion conditions must be supplied by an authorized original project; no retail stages or assets were added. Executed Godot 4.8.stable.official.6b1d9928d: `godot --headless --path native/game --script res://tests/campaign_session_smoke.gd` returned exit 0, 32 checks, zero failures, using three synthetic stages. Source commits 3aac8b36 and b86b587f. Not wired to the diagnostic scene; disk persistence, actual scene loading, gameplay, graphics and co-op are not certified by this test. No proprietary inputs committed or background tasks created.

## Campaign save storage — synthetic disk verification (2026-12-29)
Added content-independent two-slot save storage with generation ordering, SHA-256 integrity checks, bounded file size, campaign validation, independent profiles, recovery from a damaged newest slot, and fail-closed handling of conflicting or entirely corrupt saves. Actual Godot 4.8 headless execution: `godot --headless --path native/game --script res://tests/campaign_session_smoke.gd` (32 checks, zero failures), and `godot --headless --path native/game --script res://tests/campaign_save_store_smoke.gd` (37 checks, zero failures). Both exit 0. Commits 58707d2b and ca54a3bc. Single writer per profile; no OS power-loss durability guarantee, gameplay scene integration, autosave trigger, or network sync. Synthetic fixtures only; no proprietary content or background tasks.

## Recompilation input preflight — verified private inputs (2026-12-29)
Inspected external kit README, LICENSE, THIRD_PARTY_NOTICES.md, game.toml and CMakeLists.txt (pinned blob references in docs/RECOMP_INPUT_PREFLIGHT.md). Version 0.1.1 is an owned-input setup kit without recorded playtesting; current CMake sets PSX_NETPLAY OFF and MAX_PLAYERS 1. Kit and framework have noncommercial restrictions; launcher MIT per upstream notices. No upstream code imported. Added read-only generic preflight tools/disc_preflight.py and test_disc_preflight.py. Actual Python execution: new suite 9/9; all tools test discovery on local Drive snapshot plus new tests 34/34. Streamed real user-supplied three fragments without concatenation: 549601248 bytes; SHA256 fbe948f0377674b9b2322b5679674d5d13ce36fc7a33738843bafdb63aeebc25, MD5 431ec433e3414a68a88ad2ddc8433c18, SHA1 0a9d92233b45cdca15827514ed74d482e265670a, CRC32 85185805. CUE single MODE2/2352; supplied BIOS 524288 bytes, SHA256 71af94d1e47a68c11e8fdb9f8368040601514a42a5a399cda48c7d3bff1e99d3. All match expected configuration, preflight exit 0. Actual upstream clone attempt rejected by TLS certificate validation; CMake/Ninja absent from PATH; no native build or compatibility test performed. Source commits 6ec00d3d, 898f4600, 28f37018. No private inputs, proprietary game assets, BIOS, or generated retail code committed. No scheduled tasks.

## Direct fragmented-disc inventory — verified (2026-12-29)
Added bounded virtual reader tools/raw_disc.py and updated disc_audit.py to operate directly on ordered split files without creating a merged image. Reader rejects out-of-range requests, unsupported data sectors, duplicate files, changed fragment metadata and nonintegral sectors. Directory validation rejects sector-crossing records, malformed paths, duplicate file records and truncated boot payloads. Actual synthetic tests test_raw_disc.py: 9/9; full local tools suite 43/43 (Drive snapshot plus new tools). Actual execution on three private parts: SHA256 fbe948f0377674b9b2322b5679674d5d13ce36fc7a33738843bafdb63aeebc25, 549601248 bytes, 233674 sectors, 1140 file records, boot SLUS_002.54, PC 0x8008db88, GP 0, load 0x80080000, payload 79872 bytes; exit 0. No asset extraction, game execution, or gameplay compatibility claimed; only read-only directory/header inspection. Tested blobs c7df87bd0b21eb1104cd1d1fdd979a8bc5d07369, 878de35f86812a6c54bafb9bae7c11e7bda78773, 9c2e7589b3264349db99b09e75a3e2a9d7dd2e6a. No background work or proprietary content committed.

## Native sector scan — full physical EDC coverage (2026-12-29)
Added standalone C++17 read-only raw sector scanner and synthetic regression suite. Compiled with Debian GCC 14.2.0 using -O3 -Wall -Wextra -Wpedantic -Werror; build exit 0. Executed against all three private original image fragments in order: 233674 sectors, Form 1 138343, Form 2 95331, EDC verified 233674, absent Form 2 EDC 0, mismatches 0, bad sync/mode/subheader all 0; exit 0. No ECC parity, game execution, or gameplay validated. Actual test_raw_sector_scan.py 8/8; full local tools suite 51/51. Source blobs 9fd7015284347c92774573610f7394255d77e9c0 and 48fbbb1e7a7adc7619259933fc944f39322b56d1. Linux only tested, PowerShell instructions provided. No proprietary inputs or compiled game code committed. No background work.

## Generic campaign runtime integration — synthetic scene verification (2026-12-29)
Added native/game/campaign_runtime.gd with injected stage factory, transactional scene swaps, active-source validation, checkpoint restoration before attachment, save on committed progress, explicit save retry, and ending handling. Actual Godot 4.8 headless execution: campaign_session_smoke 32/32, campaign_save_store_smoke 37/37, and campaign_runtime_smoke 34/34, all exit 0; total 103 checks. Source blobs d575d2d69838c85941190a69ace573d0cfe504ae and 9f95bf44cf972b0121ec4e71839be572c47bacfd. The runtime module is not installed into the retail diagnostic preview; synthetic nodes only, no original-game execution or campaign compatibility validated. Single-writer synchronous scene factory, no multiplayer or graphics integration. No proprietary assets/code committed and no background tasks.

## Existing upstream setup host v0.1.2 — verified launch and disc recognition (2026-12-29)
Direct GitHub API now accessible; downloaded v0.1.2 official Linux and Windows setup archives, both match advertised SHA-256 (see docs/RECOMP_INPUT_PREFLIGHT.md). Windows archive unzip test passed, not executed. Linux extracted setup host ELF x86-64, all ldd dependencies resolved; actual --help exit 0. Reassembled only the supplied private byte fragments into a private BIN, matching original SHA256; existing upstream --launcher-disc-check with local CUE and BIOS returned exit 0, expected/observed SLUS-00254, verdict=1, iso=1, handoff=0, crc_required=0. Added one-shot tools/setup_smoke.py and parser tests (8/8); tested wrapper against actual official Linux host and user inputs, recognized exit 0. Full local tools suite 59/59. Host's CMake still disables netplay and supports one player. No native retail code generation, BIOS boot or gameplay occurred; full campaign execution and Windows runtime remain unverified. No game data or external kit code committed; no scheduled tasks.

## Native co-op integration investigation — 2026-12-31 (separate branch)

Based on enhancements-foundation ae96b6f67125026220f7b6e0e64226872d3bc520. Inspected full E01–E12, exact Pitfall v0.1.2 owned-input kit, PSXRecomp/recomp-ui/recomp-net/retcomm-rbengine pins and current MegaManX4Recomp native co-op architecture. See [coop/README.md](coop/README.md) for precise source links, licenses, test commands, and ordered game-specific integration gates. Added an experimental direct patch to the actual title build, selecting native two-seat netplay with fail-closed real-library checks and loopback lobby default. Added a one-shot read-only Level 01 native debug probe, constrained to exact private disc/overlay identity and a stable CPU frame. Actual Linux suite 17/17 CTest and 75/75 Python tests pass; pinned transport build and two local UDP processes each admitted the same 120 ticks. Transport suite 33/35 passed (IPv4 discovery failure and rollback driver timeout); ICE compiled, three local ICE tests passed and one exceeded time bound. Native title CMake selected both real network engines and two seats before stopping at missing OpenGL development libraries; no linked game or Windows/Internet co-op test. No second actor yet: verify native buffer registration, object allocation, original update/render and GP-dependent state before writing gameplay hooks. No new isolated rules, cosmetics, music or schedule. Existing working branch and installation remain untouched.

## Native co-op — private original input generation and two-seat ingress qualification (2026-12-31)

On the separate native-coop-integration branch, acquired verified original BIN fragments/CUE/BIOS from the user's project Drive root; private payloads 21/21 matched existing inventory. Real PSXRecomp generation 403 boot functions, 402 dispatch entries, eight shards; fixed GL dependency and linked actual two-seat netplay-enabled native Linux executable with generated original code/retail BIOS. Native Debug runtime entered original game at frame 107 in diagnostic HLE-boot mode and rendered original legal screen; stock LLE headless run did not reach game entry within bounded test, no first-level gameplay or 2-PC online claimed. User separately confirmed original solo Windows level play. Audited actual BIOS two-port registration, per-level packed and held/pressed native fields: 11/11 main levels validated directly from disc. P2 legacy debug/vertex-editor consumer identified, must be isolated before co-op player pass. Level 01 candidate actor update 0x8002ACC0 (caller 0x80021A98), 74 GP-relative fields; do not duplicate world/paused state. Actual local UDP transport + production SIO qualification passed 120 ticks and 712 checks per peer, both clean and under simulated delay/jitter/loss. Existing probe updated for each verified level and diagnostic frame ring. See coop/README.md for limits and commands. No game asset/generated code, second actor, camera, Windows build or WAN session claimed; no working-branch changes, cosmetics, scheduled tasks or automation.

## Native co-op — reserved P2 ingress and guarded original actor constructor (2026-12-31)

Implemented actual pinned framework and title integration on native-coop-integration: canonical second-seat input isolated from legacy port-2 debug consumers, native profile delay-sync only, two seats, opt-in headless SDL fix, original Level 01 actor constructor/update hooks with code-identity and pointer guards. Added explicitly offline-only isolated original-constructor experiment and developer harness. Exact privately owned HARRY.PFT verified (15 parts); original allocation path statically mapped. Actual Linux generated native executable linked; two native processes booted to the game via diagnostic HLE and shared P2 input (original bfff, legacy ffff, actor bfff), 48/48 matching digest samples through tick 1792. Harness validated guard/constructor-call contract with stubs, not real guest construction. No independently moving/rendered second Harry, camera, collision, boss, level progression or Internet match verified. See coop/README.md for reproduction and remaining gates. No changes to working installation, main or enhancements-foundation, no proprietary inputs/generated binaries committed, no automation.

## Native co-op — live second Harry object, original pose path (2026-12-31)

Reached actual Level 01 initialization by original menu and New Game path in a disposable native Linux build; unlike the previous mock, the original guest constructor ran in the game and built a distinct 15-node Harry object in Expansion-1 at 0x9F000080, 1424 bytes; guarded checks confirmed the original root slot unchanged and all 15 unique IDs. Controlled stop exit 0. Added another direct native hook for the original explicit-part-table animation routine 0x80053FB0 at the exact initialization call; offline-only, checks bounds and identities, invokes it on P2's table and checks original P1 body and P2 pose. Updated Linux build linked, developer harness passed (guest calls mocked there). Actual online allocation, movement, rendering, collision, independent cameras and campaign are still unverified. Next integrate deterministic per-level/session actor lifetime and player-specific state while preserving original world logic. See coop/README.md.

Follow-up live qualification: second fresh boot of the new pose-hook executable reproduced the original constructor result exactly; ran to frame 4329 and exited 0. The game still displayed the original Wilderness loading comic; no pose/update trace yet. Do not equate body allocation with a playable second character or successful native pose test.

## Native co-op — deterministic shared actor construction v3 (2026-12-31)

Moved the already live-proven Level 01 original constructor into the experimental two-seat shared simulation profile (new compatibility identity btj-native-coop-actor-v3). Native session reset, per-level arena reuse, guarded deterministic creation and canonical plugin state hash integrated. Separate P2 held/pressed/tick descriptor receives admitted controller input at guarded original actor entry, never P1 or legacy port 2. Source harness verified input edges, duplicate ticks, arena reuse, reset, checksum and offline opt-in; guest calls mocked in harness. Actual updated native Linux executable linked. No playable second movement/camera/render/collision or complete online campaign claim. Regular offline and protected branches remain untouched.

Live v3 result: two native loopback clients with separate private profiles reached actual original Level 01 gameplay, constructed separate P2 body on both (15 unique nodes, 1424 bytes, root 0x9F000080), matching nonzero actor hash from sim 4224. Same 11 actual P2 held/pressed state changes through guarded original update from sim 4699 to 4891; 119/119 full digest matches through sim 4896 including 22 nonzero actor digest samples; final frame 4898 screenshot identical, both exit 0. Only original P1 displayed, no P2 motion or WAN claim. Added explicit PSXRecomp session-owned allocation target contract, passed pinned framework memory/session unit test and rebuilt final executable; final fresh peer startup test 9/9 matches to sim 256, both reached game entry frame 107 and exit 0. The longer in-level test used the immediately prior fresh-session v3 build with identical actor source prior to the CMake session-reset flag. Rematch lifecycle still needs real testing.

## Native co-op — guarded original root-motion pose v4 (2026-12-31)

Added exact native button-byte conversion (from original BIOS decoder), eight original camera-relative directional heading offsets, per-P2 animation state/frame/heading/tick, and original loaded frame descriptor lookup for idle state 0 and directional state 8. Calls original native pose/root-translation routine at the exact recurring original animation edge with P2 table, rejects unsafe indices/pointers or stale ticks and checks original P1 body and table unchanged. Spawn-bounded directional motion qualification only; no terrain/collision/jump/attack/world registration/drawing yet. Native source harness passed strict compile and boundary tests with mocked guest call; updated real session-owned Linux build linked. Static candidate P2 rendering mapped to original packet-append path and framework GPU-DMA aperture, not enabled. New compatibility identity btj-native-coop-motion-v4.

Live exact v4 result: two native session-owned Linux clients in actual original Level 01 used original loaded directional state 8 and pose routine to independently translate P2 root (not invented velocity) and switch idle/directional pose. 30/30 matching pose events, 24 actual movements, 19 distinct X/Z positions and four yaw values; P1 root/table/body unchanged at each successful private pose invocation. 27/27 P2 input changes; 121/121 full common digests (10 after motion began) to sim 4512; identical final screenshots and controlled exit 0/0 at frame 4528. First three original steps moved Z +90 each. P2 is not rendered yet; motion remains bounded without terrain/collision, jump or attack integration. Next: native original body rendering with safe separate GPU-DMA packets and actual terrain/actor interactions. Strict harness passed and sanitizer run clean. No working branch/installation changes.

## Native co-op — guarded original second-body draw v5 (2026-12-31)

Integrated actual original recursive renderer 0x80052880 at the exact P1 Level 01 draw call, with original camera/ordering table, separate P2 root and heading, distinct part-output memory and per-buffer private GPU-DMA packets instead of stock packet cursor consumption. Restores original cursor, caller arg, scratch GP/GTE, checks P1 body invariance, validates appended 24-bit ordering-table chains and restores old OT on failure. Owned original 3DPARTS.PFM privately verified by existing parser (15 Harry meshes, 543 structural polygon records). Pinned GPU aperture and linked-list timing tests passed, strict harness and ASan/UBSan passed with mocked guest renderer; actual native v5 executable linked. Native live draw and visible P2 require real two-client verification; original collision/world/independent camera still pending.

First real v5 run: both original LAN clients executed native draw hook 123 times with identical traces; first sim-4201 draw linked 543 real packets/21700 bytes, then all subsequent draws emitted zero; only P1 visible. 122/122 full core digest matches to sim4544, both exit 0 at 4567. This is native packet generation but not successful visible second-player gameplay. v5b corrects the native draw coordinate projection (original origin offsets and temporary live P1 ground-plane Y/flags/scale, restoring separate root afterward); strict harness and native rebuild passed. Actual independent full terrain remains separate work.

Confirmed v5b live visible result on exact final native session-owned Linux build: both local UDP peers rendered two distinct original Harry models in actual Level 01. First draw 543 original packets, 163/163 common nonzero matching draw events (49,015 packets; 250–543 per frame), 87/87 common pose events (72 actual root movements, 49 positions), 41/41 common input events, 126/126 common core digests to sim4672 including 15 after drawing began. No draw/motion rejection or reported divergence. Both exits 0 at frame4690. 16/19 sequential screenshot pairs matched bytes; extra end tick and asynchronous animation phase differences are not same-tick screenshot failures. Actual two-character screenshot privately delivered to user. Final strict and sanitizer harness passed. Current bounded visual qualification uses same P1 camera, P1 local ground plane for P2 display and independent horizontal root motion; full original P2 terrain/physics/actions/interactions/camera/campaign/WAN still outstanding. Primary next gate is original P2 terrain and collision, not cosmetics.

### Native co-op v6: independent original floor height, player pass-through, shared pause

Continued only on native-coop-integration. User specified full co-op contract: no Harry-vs-Harry collision; separate health/health-pickup availability and lives; both receive separate extra-life increments; shared score, kills/pickups/progression; wait at end until both arrive; either player pauses/resumes the same world; two-party confirmation of level/load and post-level continue/menu; separate offline/online saves. These are documented acceptance criteria in coop/README.md and precede other enhancements. No independent rules-only module.

Recovered verified private disc and source pins in a fresh workspace. Additional original Level 01 review distinguishes triangle attribute 0x800354B8 from original height interpolation 0x80035720 (native wrapper 0x80033508 writes GP+0x290). v6 invokes the latter at P2's own X/Z with guarded terrain triangles, restores GTE/scratch, combines native animation Y and actual surface Y and projects against world origin, freezes movement on invalid surface or paused game step. P2 rising canonical Start edge routes through the real original pause consumer at the exact guarded gameplay update, not legacy editor input. Strict-warning native harness plus ASan/UBSan pass with owned anchors/mock guest calls. Fresh native Linux game generation/build linked successfully.

**Actual two-peer LAN Level 01 run**: 20/20 matching native P2 terrain samples (Y 8,6,3,0 while original P1 floor stayed 8 on return path); 19 actual movement events, P2 crossed P1 at identical world coordinates and continued, no mutual blocking in this bounded native motion path. Both P2→P1 and P1→P2 pause/resume succeeded in original game; both peers read the original running/paused step as 1/0, and P2 movement froze while paused. 121/121 canonical digests, 97/97 native draw events, every common draw nonzero, five paired private screenshots byte-identical. Gameplay complete at frame 4987; sequential debug quit reported emu busy/frozen, driver exit 1, cleanup terminated processes. Not clean rematch/shutdown. Exact original health, heal stock, campaign counter, score components and completion trigger mapped for later per-seat/shared-world hooks; not implemented health/lives/pickups/score or exit confirmations yet. Next: native terrain/world collision and jump/actions (with Harry-vs-Harry always excluded), per-slot combat/health/stock/lives plus shared event ledger, camera, completion/save/menu consensus, other levels/bosses and actual Windows/WAN. Only experimental branch, no assets/working installation/automations/cosmetics.

### Native co-op v7: original jump/airborne/landing and melee body actions

Continued only on native-coop-integration using user-authorized original disc, exact pinned PSXRecomp and original kit. Added bounded original player action phase routing, independent vertical base/counter and original native height/pose composition to the same actual P2 hook. Original Cross states 14→48→28 (standing) and 1→49→37/9 (directional), original gravity 5*n²/clamp rule and native sin/cos forward drift; original Square standing/moving attack clips 12/51; no enemy damage yet. Conservative 128-unit surface step gate retains spawn envelope until full native platform/obstacle/actor-collision implementation. Profile v7 linked, strict harness + ASan/UBSan passed. Actual local UDP retail Level 01 run: 63/63 matching native P2 action events; actual original P1 standing jump reference matched all 17 takeoff/fall world-base/frame/counter tuples, original P1 landing starts frame 1 vs P2 0 (one-step landing timing refinement needed). P2 actually paused midair by P1 and resumed by P2, directional jump and standing/moving native melee animated. 127/127 canonical digests, 159/159 nonzero original draw logs, both exited 0; debug quit replies busy/frozen, no rematch proof. Directional forward travel bounded, all world collisions and combat hits not yet qualified. Native object type-23 unique original Level01 exit and POWERUP region/slot arrays/material type0/3 healing stock grants +1/+5 traced for deterministic shared-event/per-player implementation. These and user-specified co-op requirements precede secondary features. See coop/README.md for actual evidence/remaining blockers.

### Native co-op v8b: individual original healing pickups, shared score, isolated save cards

Added guarded actual native original powerup begin/end hooks and stable region/slot ownership for Level01 type0/3 healing stock, independent P2 stock/initial health and lives, common original native score credit once. P2-first adds the native base-score adjustment, P1 subsequent native stock grant cancels the adjustment without duplicate points. Native P1 state remains unmodified by P2; native P2-only visual availability after P1 consumes and health use/damage/death still unfinished. Actual Level01 first v8 test revealed the loop can cross netplay ticks: P2 reached the item but no grant, P1 stock1 native state2 not observed by bridge. Corrected v8b using original pose-generation timing with actual post edge evidence, strict + ASan/UBSan harness passed. Bounded root radius 0x400 reaches genuine first healing pickup; original terrain guards remain. Correct native landing timing (start frame1) verified in actual jump.

**Actual v8b two-native-client LAN**: P2 touched region30/slot2 via real controller input at sim4731: P2 stock1, P1 stock0, item native state0 still available, native common base10. P1 later touched original same item at sim4800: P1 stock1, P2 stock1, item native state2, common grant count1, base0 and P1 stock10-point contribution (no duplicate). 2/2 matching real pickup logs, 119/119 core hashes, 75/75 nonzero original draw logs, both exited0; debug quit replies busy/frozen. Reverse claim order and type3 +5 proven by harness only. Both native host/guest co-op save namespaces now bind separate btj-coop-v1 cards; two distinct offline sentinel test files byte-identical after real runs, no sentinel imported and proper blank co-op cards created. No complete P2 save/load persistence yet. Original enemy/world contact review identified actual monster region-slot tables; next implement real enemy/obstacle hit damage, P2 health use/damage/respawn, joint progression/camera and campaign coverage. Protected branches, user's installation, cosmetics/music and automation workflows untouched.

### Native co-op v9: one shared object, both independent grants

Owner clarified v8b's two-contact rule: a single pickup by either Harry consumes one original world object, distributes personal healing/usable stock/extra lives to both; crystals, other score-only items, quest stones and kills credit the common world/score once. Updated the actual Level01 native pickup transaction, not a synthetic module. P2 native coordinate contact now sets original state2 and 16-bit timer100, adds the original amount to both P1 native and P2 separate stock; original P1 collection distributes P2's grant in the guarded post-pass. One region/slot ledger, no duplicate base-score offset, or second physical pickup; P1 processing wins same-step duplicates. Original life type4 is confirmed +1 to GP+0x27C capped99, and death decrements it before using the separate campaign continue counter. P2 now stores actual life and continue fields separately; type4 distributes each personal capped increment. Strict source harness and ASan/UBSan pass with owned native anchors, both orders/simultaneous, +5 heal and life increments/caps with unequal balances, P1 pickup when P2 terrain invalid, pause and transition rejection. Type4 and +5 harness only, native use/death/respawn not yet implemented.

**Actual v9 two native clients, loopback UDP:** P2 touched native slot30/2 at sim4731; both stocks 1 and native state2 immediately, P1 still at spawn. P1 walked through that consumed position and touched adjacent distinct native slot30/1 at sim4824; both stocks2, both native states2, common count2, base0 (20-point original stock contribution once). No additional pickup after hold/jump. 120/120 matching core hashes, 2/2 pickup events, 83/83 original nonzero draws, 21/21 standing jump/land events, both exited0 (debug quit busy/frozen; not rematch proof). Offline card isolation passed again. New compatibility btj-native-coop-shared-pickup-v9, actual ELF SHA256 54477653a5b3798873e95afea64d974b1cedb327c4ac8c2ba62482ee04cf78c1. Original Level02 powerup code directly mapped: different native healing/life counters, two separately selectable stocks capped9 and actual native use/debit/timer/world-effect paths; shared 500-point type1 candidate. Level01 real healing mechanism type1 and end-level floor(score/2500) life-award path verified statically. See coop/README.md for exact addresses and qualification boundaries. No new Level02 gameplay, arbitrary item labels, complete collision/combat, health usage, independent cameras, shared results/save/load or WAN/Windows claims. No changes to protected branches, installed game or secondary enhancements; no automations.

### Native co-op v10: original energy pillar and cross-level rule map

Owner clarified the original energy pillars (not pickable health kits), individual healing and item use without stealing the other's allowance; shared collectibles, kills, checkpoints/save activation and respawn at the last team checkpoint, common score and independent life bonuses, optional local partner name/health/items/distance/compass HUD only after full co-op. Sourced original-game guide, screenshots, item descriptions and exact native code. Explicitly verified in all eleven original main overlays the same resource-debit/+8 HP/cap255 algorithm, not guaranteed full heal: separate native GP offsets, actual per-level pickup switches, life grants and original resource types are mapped in coop/README.md. Other healing effects/finite vs unlimited station nuances still require event-specific verification. Updated existing actual Level01 native hook to give separate spendable Lucense balances with one common collectible count; P2 regeneration at the actual original type1 MECHANIC pillar contact/cadence uses its own balance and HP only, does not alter P1 stock/HP. Guard original mechanic census/type/contact/debit identities, XZ radius²65535 and native counter&3 cadence. Strict and ASan/UBSan source harness exercised both real original pillar slots with simulated damage/contact fixtures; 240→248, cap255, personal debit, empty/full/dead/outside/paused/wrong-table rejection, P1 original spend separate from P2, shared grant/dedup and lives regressions. Real regeneration traversal and damage/death still unfinished. Actual ELF SHA256 62720d7e0b9609f84432275304f856eb20357b3c7166390f15722eeeb558f518, compatibility btj-native-coop-lucense-v10.

Actual two-native-peer Level01 loopback: P2 collected slot30/2 sim4731, P1 collected slot30/1 sim4818; both stocks 2, native both slots gone, common collection2, base0. 128/128 canonical digests, 2/2 shared pickup traces, 165/165 native draw traces (105 nonzero, 60 P2 off-camera), 21/21 native P2 jump/landing traces. Attempt to reach slot30/11 boot with actual P1 controls stopped at bounded route; P1 suffered original life loss 5→4, boot stayed available, no live boot or P2 regen/death/respawn evidence. Both exited0 (debug quit busy/frozen); no rematch/Windows/WAN qualification. Mapped native checkpoint position 0x800888C8 and actual restore routine, four Level01 checkpoint slots, actual save transition candidate; native joint checkpoint/respawn yet to implement. Source-backed rule map, exact tests and limits in coop/README.md. No protected asset, secondary feature, working installation, main/enhancements-foundation change or automation.

### Native co-op v11: common checkpoint, independent P2 respawn, targeted native fixture

Owner requested diagnostic placement of either actor at original placed objects, not arbitrary synthetic pickups, with full ordinary traversal reserved for final gameplay qualification. Guarded actual Level01 native checkpoint contact now uses original type1 state1/cooldown128 and native checkpoint restore XYZ; original P1 activation is observed at the pickup boundary and P2 activation writes the same shared checkpoint. P2 zero-HP handling executes at the trusted native pose boundary: original surface height at shared X/Z, P2-only life debit and reset to HP255, no P1/world reset. Last life is debited once and P2 waits; native P2 enemy/trap damage, native P1 death isolation and P1 respawn from P2 checkpoint still need work. Strict source harness and ASan/UBSan with mock guest calls passed on original Level01 EXE/HARRY/POWERUP/MECHANIC inputs (leak detection unavailable under this environment). Production native Linux ELF SHA256 68731bdf0f977b998655f0db23888a36c42880dd6bb1f61eb9db3b0a06c90700; production identity btj-native-coop-checkpoint-v11. Explicit test-only source fixture has different identity btj-native-coop-checkpoint-v11-fixture-v3, ELF SHA256 70c96c74f1712fd879f22dbe4fecfdf9b8f293bb993a5f0dba15e2d40cfed053; verified no fixture PASS marker or fixture ID in production binary. Fixture seeds only test actor position/HP, never item grants or native item state. See coop/README.md for guarded native code, actual test evidence and next original enemy hooks. No proprietary inputs or executables committed; no changes to main, enhancements-foundation, installed game or cosmetic features.

**Actual v11 native loopback fixture v3, partial success:** both real native clients reached Level01 at sim4698; P2 collected original boot region30/11 at sim4725, each life count 5→6. Original pickups region30/2 and /1 at sim4728/4731 gave each personal stock2, common collected2. With diagnostic HP239/239, P2 actual station24/0 contact restored 239→247→255 using only its own stock2→0; P1 HP239/stock2 unchanged. P1 original station function then restored its own HP239→255 and stock2→0, P2 unchanged; common collection unchanged. All five matching stages and 122/122 canonical digests through sim4992. Actual checkpoint region25/0 did not activate before timeout4999, so no native respawn test stage, both process exits0 but fixture driver exit1. v1/v2 earlier stopped before boot pickup, each 112/112 digests; v3 resolved boot diagnostic timing without seeding item state. Next diagnose real checkpoint contact/region/Y guards, then native enemy damage/death and P1 isolation. Independent gameplay cameras, all other levels and full normal/WAN/Windows testing remain open. No cosmetic/menu changes or automated jobs.

### Native co-op v12: original remote checkpoint cooldowns (2026-12-31)

Restored fresh cloud build with exact source pins and verified private disc hash; generated 403 native functions, 402 dispatch entries, eight C shards, rebuilt actual Linux ELF with original BIOS and private inputs. Improved diagnostic harness to read actual POWERUP states/timers and GROUND geometry: all four native checkpoint tiles pass actual terrain denominator guard (guest calls mocked). Isolated checkpoint-only fixture v4 native two-peer run: 122/122 matching digests through sim4992; all four markers remained live state1 (91 identical reports), no activation by timeout4998. Original native marker reset sets state1/timer80; native timer decrements only in the P1 region list. Implemented guarded extension of native type1 remote countdown to shared world, skipping P1-visited regions and applying exactly one timer decrement per admitted post-pose edge; state0 only at native zero, no fake activation, other types unaffected. Strict warning and ASan/UBSan actual-input harness passed (remote cooldown dedup, pause, invalid list, unchanged P1 region, both previous checkpoint/life tests). Explicit diagnostic profile v5-cp and production v12 are incompatible with previous profiles and each other; no fixture in production object. Fresh fixture ELF dc206e0036c3fbd5070589f27b36f14d694ebc7fcae6186fa3a8a7d13ff3d96f; live v5 re-test passed as recorded below. Owner confirmed co-op separate autosave on original save marker, later Exit to Desktop and locked Extras/Cheats after 11 levels, no encyclopedia; recorded only, no menu implementation. No original data, binaries or build caches published.

**Actual v12 checkpoint-only v5 PASS:** native LAN loopback both peers reached Level01; four off-region markers naturally reached state0 at first guarded post-edge tick4698. At sim4731 P2 contacted actual checkpoint25/0 via diagnostic placement; canonical ID801/XYZ -32208,-3,25648, native state1/cooldown128. Seeded fatal P2 HP away from the checkpoint, actual native production handler at sim4736 restored P2 HP255, exact shared checkpoint X/Z, P2 life5→4, P1 HP255/lives5 unchanged; sim4737 pass. 115/115 matching canonical digests and 2/2 matching fixture stages, both process exits0, driver exit0 (debug quit busy/frozen, no rematch). Restored and rebuilt ordinary Linux production ELF b83182afd98ba764c238a36c7f44ff7808dd24740404308ec50e3c03e6cd4fa4, no test identity or marker, fixture driver refuses it. No actual enemy/trap damage or native P1 death certification, complete natural traversal, other levels, Windows/WAN, save/menus or full co-op claim. Next native P2 damage and enemy death, P1 isolation, shared world traversal and progression. No assets, binaries, secondary features, other branches or automation changed.

### Native co-op v13: original type2 combat contact (2026-12-31)

Recovered exact private disc and source pins, generated native boot game (403 functions, 402 dispatch entries), compiled actual Linux fixture. Added title-owned exact-word online instruction hook registration separately from package plans and native kit instruction sites, no PC redirect or guest re-entry. Production Level01 type2 enemy contact uses prior original P2 model output body0 / attack0xB0, verified origin, pose, root, tick and exact enemy call/region/type/state. P2 damage uses original radius²79999 and 24 HP (clamp 0), original hurt state58 and loaded clip length, enemy state0x1D; P1 HP/pose unchanged and original damage pass retained. P2 attack uses actual native radius²149999 to admit the original attack/death branch; native kill/timer/score/particles/sound remain single world pass, P1 valid hit precedence. Strict actual-source harness and ASan/UBSan passed with owned EXE/HARRY/POWERUP/MECHANIC/GROUND/MONSTER inputs and mocked guest/anchor outputs; no actual native death claim from harness. Dedicated combat-only native fixture seeds P1/P2 positions at real original type2 enemy, never enemy health/state or score; driver supplies actual P2 Square input, requires personal damage and native shared kill. Linux fixture ELF 5426ea13faac207987bae7517ac1dfba1addd82743c21032c303c8633d02b244, live two-peer qualification passed as recorded below. Normal ID btj-native-coop-combat-v13, explicit test identity btj-native-coop-combat-v13-fixture-enemy. Distant P2 enemy activation, other types/traps, P1 death and full campaign remain open; no secondary features or protected data published.

**Actual v13 original type2 network combat PASS:** two original native clients reached Level01; position-only fixture moved actors to actual type2 enemy region30/0. At sim4730 original native body contact distance²1297 triggered P2 HP255→231 while P1 HP255 stayed unchanged, genuine hurt state58 length11, one hit. Native enemy reaction advanced and returned to state0. Real P2 Square input sim4761, native melee state12 frame1 and attack distance²3174 at sim4769 selected actual original enemy death store state0x22 and original shared kill counter incremented once, P1/P2 HP255/231. Both peers stage8/9 passed, 116/116 common canonical digests through sim4800, 2/2 matching events, one damage/kill each; both processes and driver exit0 (debug quit busy/frozen, no rematch). Ordinary Linux ELF e4d6a7b8f83ea85e8cbf191a3adb95139d32040bc7233b3ee2c49f93c60e3685 rebuilt without test identity or fixture markers; fixture driver refuses normal binary. Not natural traversal, other enemy types, P1 death isolation, remote P2 AI, WAN/Windows, complete campaign or full v13 pickup/checkpoint live regression. Next actual P1 death isolation, other enemy types/traps, remote interest, progression. Original assets/binaries and other branches unchanged.

### Native co-op v14: personal P1 normal-life respawn (2026-12-31)

Recovered exact private disc/source pins, generated and rebuilt actual Linux game. Original death branch at 0x80022340 precedes native P1 life/death/continue/world-reset path. Added guarded online-only callback at that exact instruction: sample common checkpoint floor from actual trusted native terrain or P2 marker, verify cached original P1 idle animation and existing original body-anchor table, restore P1 only to shared checkpoint, one personal life debit and HP255, rebase previous native model anchors to avoid stale corpse contact, select existing native non-death destination. No PC redirect or guest re-entry. Original P2 state, common marker/score/objects/enemies/continue counter untouched by this handler. Last-life and rejected contexts still fall through original path; complete continue/other death variants remain explicit blockers. Strict actual-source harness + ASan/UBSan passed with owned data/mocked guest calls, P1 death gate/paused/stale/last-life tests plus prior checkpoint/combat regressions. Dedicated real two-peer fixture repeats type2 native damage and kill, activates shared P2 checkpoint, collects original item and seeds P1 HP0 (not native death flag), then verifies one personal P1 respawn and preservation of common killed/collected state and P2 individual health/lives/stock/position. Actual fixture ELF e1fd6a7e2f7449e98b8362b9b5329cf8977e896fc80793f77e9a68d051e1282f; live test passed as recorded below. Normal ID btj-native-coop-p1-respawn-v14, diagnostic btj-native-coop-p1-respawn-v14-fixture-death. No secondary features or protected data published.

**Actual v14 extended two-peer P1 death PASS:** native Level01 both peers; v13 type2 one P2 damage (255→231) and one shared kill/scorecounter1 at4730/4769; actual P2 checkpoint25/0 at4805 (ID801), shared original crystal30/2 at4812, stock1/1/common collected1. Diagnostic HP0 for P1 only at4817; actual original death flag/branch at4820 triggered production P1 isolated respawn HP255, lives5→4, exact shared checkpoint X/Z. P2 HP231/lives5 and X/Z remained unchanged, stock1/1 and shared item consumed, previous enemy state0x22 and native kill counter1 preserved. All five matching stages, 117/117 canonical digests through4832; one damage/kill/item/respawn each, no draw or pickup rejection, both processes and driver exit0 (debug quit busy/frozen; no rematch). Production native Linux ELF 2bc94d5c90b20c8df89b83640b6d4d171d27e182f4794a60f919c74e48b228bb rebuilt without fixture identity/markers, driver refuses it. Actual P1 normal-life seeded fatal HP only, no naturally traversed campaign, complete last-life/continues, all other enemies/traps, remote AI, cameras, Windows/WAN, saves/results. No proprietary inputs or binaries published; no other branches/secondary features changed.

## Online co-op v15 — native nearest-player type2 targeting
Level01 original type2 broad-phase/distance/charge vector now considers both Harry positions, preserves native P1 priority on exact ties, and uses the original native charge stores rather than duplicating an enemy. Scope remains already-visited original regions; remote region activation, special interactions (Level01 types0/1), traps, all other overlays, last-life policy, cameras and shared saves/exits/results are open. Actual retail monster table audit covers all eleven level datasets (derived counts only, IDs overlay-local); strict input harness and ASan/UBSan passed. Native two-peer qualification pending. No proprietary assets or secondary feature changes. See coop/README.md.

v15 live qualification passed on two native local UDP instances of retail Level01. Two identical real native charge vectors directed toward P2, P2 personal damage, original shared kill, shared checkpoint and pickup, P1 isolated respawn; 5/5 stages, 117/117 canonical digests, clean process exits and strict driver exit0. Native broad-phase extension outside P1 radius is harness-only; remote regions and special types0/1 still open. Ordinary production rebuilt, fixture excluded and driver refused it. See coop/README.md for exact test scope.


## Online co-op v15.1 — native qualification preparation (source only)
Cloud native build/launch attachment unavailable. Kept checked v15 native ingress and compatibility ID unchanged. Expanded the local original object audit to all three table kinds with validated region/slot placement queries; hardened the two-peer sampled digest verification against missing interior counterpart samples, conflicting duplicates, malformed samples and missing stage coverage; added Python regression cases. These new source changes were not executed. Next run the new regression and actual-input audit, then native special interactions/traps; last executed native v15 remains the verified baseline. No assets, executables or optional features added.

Cloud attachment recovered. Executed the precise v15.1 Python sources: `python -m unittest discover -s coop -p test_coop_audit_evidence.py -v` passed 9/9 synthetic regressions; `python -m py_compile coop/*.py` exited 0 for the restored scripts. The cloud workspace reset, so real original-input audit and native two-peer rerun remain pending. No new native behavior certified.

## Online co-op v16 — native type0 mechanism contact
Restored private original inputs and pinned native build kit; all 33 real object tables audited. Added guarded native quadrilateral contact based on actual original model vertices and GTE results, P2 own X/Z/Y, original 16HP and clip57 with no P1 or obstacle-state mutation. Strict and sanitized original-input harness passed (geometry mocked). Live two-peer dedicated fixture pending. Concrete scope: one Level01 type0 mechanism branch, existing P1-visited geometry; swept/fatal/remote mechanisms, other overlays and special interaction types remain. No UI, cosmetic or proprietary data changes.

v16 live qualification passed: two native local UDP clients, original type0 mechanic30/0 native transformed polygon; P2 255→239, P1 remained at its pre-hit239, original loaded hurt animation57 length22. One matching real hit and stage13, 117/117 strict sampled digests over0..4832, clean process exits and driver0. Ordinary production rebuilt and fixture excluded. Swept/fatal/remote collision and special monster interactions remain next critical gates.

## Online co-op v17 — original fatal type2 mechanism
Two real Level01 type2 placements, guarded native four-orientation pentagonal GTE contact, actual open phase, personal P2 HP0 routed to existing shared-checkpoint personal life/respawn, no original P1/world-death mutation. Strict owned-input harness passed (geometry mocked). Dedicated actual two-peer test pending, using real marker and open polygon with position seeds only. Scope limited to grounded idle/walk and native P1-evaluated polygons. No UI/secondary features or original files added.

v17 live qualification passed: two native local UDP clients, original checkpoint25/0, actual open type2 fatal polygon region19/0, P2 HP255→0 and immediate personal respawn HP255/lives5→4, P1 HP255/lives5 preserved, same shared checkpoint and stocks. Two matching stages, 116/116 strict sampled digests over0..4800, both process and driver exits0. No seeded death/phase, only position. Normal production rebuilt, fixture excluded. Other orientations, closed/airborne states harness-only; remote/P1-gated geometry, last-life policy and full campaign remain open.

## Online co-op v18 — remote type2 enemy-region union
Guarded append of actual P2-near type2 regions only to original enemy pass, no duplicates, restored full original region list before later passes. Actual original dispatch, targeting and shared kill path reused. Strict and sanitized owned-input harness passed (guest AI mocked); dedicated native two-peer fixture pending. Scope: Level01 type2, bounded native camera origin projection; remote mechanisms, other enemy types, additional actor collision, cameras and broader campaign remain open. No original data or secondary features.

v18 live qualification passed: actual original region25/slot1 absent from P1's original single-region30 list, P1 distance²163449425 at selection. P2 remote native damage255→231, actual Square shared native kill state0x22/score1, P1 HP/lives unchanged. 27/27 restorations, 54 remote dispatches, 116/116 strict digest samples over0..4800; both peers/driver exit0. Regular production rebuilt and fixture excluded. Distant mechanism activation, special interactions, broader world collision/cameras, last-life and other levels remain open.

## Online co-op v19 — remote type2 mechanism activation
Scoped original native mechanic pass adds P2-near actual type2 regions only, native range/phase and geometry run once. Appended-region auxiliary calls use proven native invalid-region guards. P2 native polygon evaluated before suppressing wrapped-region P1 false contact; native fatal tail guarded, original list restored. Strict and sanitized owned-data harness passed (geometry mocked). Live actual region19 pit and independent respawn fixture pending. P1 special-action pre-gates, remote moving/non-type2 mechanics, broader collision/cameras and other overlays remain open. No UI, cosmetic or original data added.

v19 final live qualification passed: actual remote type2 pit19/0, absent from P1's original single-region30 list, initial separation²1050261538. P2 actual fatal contact and personal checkpoint801 respawn, lives5→4; P1 HP255/lives5 and position preserved. 11 exact list restorations and 11 skips of each auxiliary handler, two matching stages and 116/116 strict sampled digests over0..4800. Both native processes/driver exit0. Normal production rebuilt, fixture excluded. Scope remains type2 only and original P1 action pre-gates; remote moving/trap special interactions and broader campaign remain.

## Online co-op v20 — remote moving mechanism

Extends the original Level01 remote mechanic pass to real type0 moving obstacles with native movement and second native polygon, P2-only height/pose/damage interaction, strict P1 collision suppression on appended regions. Exact instruction-site registration, separate remote-moving fixture and strict evidence driver. C harness, ASan/UBSan and 9/9 Python tests pass; live qualification pending. Swept P2 collision, mechanism carry, campaign-wide gameplay, saves/ends/menu and WAN/Windows remain unqualified.

First v20 live run did not reach contact: diagnostic placement rewrote the P2 root after its native snapshot. v20b changes only the fixture to one initial placement, with proper native pose/draw synchronization. Retest pending.

v20b confirmed real remote original movement: 99 matched dispatches/restorations, 198 auxiliary skips, 123 equal canonical digests over0..5024, original phase112 and moving Z29136. No contact qualified yet. v20c diagnostic placement at native draw edge uses the actual moving object's Y while outside its polygon before the subsequent contact test.

v20c final native PASS: actual remote type0 movement/phase, real second polygon at4730 from outside, isolated P2 damage255→239 at4742 with P1 HP255 and both lives unchanged. P1 original single-region list did not contain target25/0, separation²227583010. 16 restored passes and 16 skips per auxiliary handler, 115/115 sampled canonical state hashes (0..4768), native stage13 passed4743; driver and peers exit0. Production rebuilt with fixture exclusion confirmed. Remaining: original swept collision, broader mechanism and campaign integration.

## Online co-op v21 — native remote swept contact

Added consecutive actual P2 draw-root history and original first type0 moving contact path on remote appended regions. Original NCLIPs and native segment geometry evaluate P2 previous/current points. Native signed decisions verified, personal debit and hurt pose, P1 debit suppressed, old history invalidated on respawn. C harness + sanitizers + Python tests pass. Native two-peer qualification pending. Same-region P2 sweep, traversal/carry, other levels and full campaign not yet qualified.

v21 final swept native PASS: actual region25/0 moving native line and sequential real P2 draw roots crossed at4739, native sign-XOR confirmed private P2 HP255→239, P1 HP255 and both lives unchanged. 15 list restores and skips per auxiliary handler, 115 matched canonical samples0..4768, driver/peers exit0. Prior v20 second polygon native regression running.

Initial v21 second-polygon regression encountered the newly enabled earlier swept contact (correct private debit, not the intended second path). Revised only diagnostic placement to follow actual native obstacle motion while remaining outside before direct placement at its observed polygon; rerun pending.

v21 final second-polygon regression PASS independently: actual contact4739 HP255→239 only P2, P1 HP255, original moving phase, both life counters unchanged; 15 restored passes/skips each auxiliary, 115/115 native sampled digests. Both native moving contact branches verified separately; ordinary build excludes diagnostics. Next same-region P2 contact independence, native traversal and campaign.

## Online co-op v22 — original active-region moving contact

Extends native type0 moving contact to P2 when the target is already in P1's original region but P1 does not qualify by radius/height/hurt. No region duplicate, no P1 global mutation, exact native P1 distance validation and local slot/tick tag. Both native contact paths reuse v21 guards, preserve P1 eligible path. C harness + sanitizers and Python tests pass. Live original region30/0 shared-region fixture running; simultaneous eligible contact and broader campaign remain.

v22 shared-region native PASS: actual region30/slot0 present in original P1 list, both in physical region30, P1 outside contact radius. Original moving phase updated, native local polygon hit P2 only255→239 at4739, P1 HP255 and both lives unchanged. No appended target; 115/115 native sampled digests, driver/peers exit0. Prior remote swept regression running.

v22 remote swept regression PASS: real remote region25/0, private P2 damage at4739, P1 unaffected, 15 exact list restores/aux skips each and 115/115 matching native samples. Ordinary build excludes diagnostics. Next: both players eligible simultaneously (preserve original P1 contact while also evaluating P2), then traversal and campaign.

## Online co-op v23 — simultaneous original-region moving contact

Native original moving line evaluated independently against P2 previous/current draw points when P1 also eligible. Native P1 NCLIP results validated, CPU and original P1 damage path preserved. P2 personal 16HP, mixed prior P1 hurt gate preserves second geometry for P2. C harness/sanitizers/Python tests pass; live actual paired-contact test pending.

First v23 native fixture stopped because its initial P1 teleport itself caused legitimate native swept damage. v23b stages P1 before the next original previous-root capture, then tests the intended short paired crossing. No production change; retest pending.

v23b still had premature original P1 damage during staging; both peers rejected the incomplete test. v23c initial staging is outside native contact radius until the original previous root settles, with early HP/prev diagnostic trace. Retest pending.

v23c simultaneous native PASS: actual region30/slot0 original line, P1 original NCLIP and P2 independent adjacent-root crossing at4739. P2 HP255→239 before original P1 branch, original P1 HP255→239 within same update; both lives unchanged. Stage13 passed4740, 115/115 canonical hashes over0..4768, driver/peers exit0. Ordinary build excludes diagnostics. Next major priority is independent native traversal beyond bounded first-level corridor and campaign mechanics.

## Online co-op v24 — independent native traversal

Removed cumulative spawn envelope; each native P2 movement uses native interpolated surface height and original signed surface-normal attribute, per-update and projection guards, conservative step/slope rejection. New observational input-only fixture: actual P2 moves beyond original diagnostic corridor, encounters native surface boundary and reverses while P1 remains at start. Strict harness/sanitizers/Python tests pass; live qualification pending. Full obstacle/slope reactions, camera and campaign remain unqualified.

v24 native input-only PASS: actual P2 moved 4500 units from spawn (old1024 limit), 50 native forward updates and crossed real terrain cells, stopped on actual slope normal -2194 for three held-input updates, reversed 540 units in six updates, P1 stayed at original start, HP255/255/no life loss. 120/120 matching hashes, 3 stages, both peers/driver exit0. Ordinary build excludes diagnostics. Next native slope/fall/ledge and jump traversal beyond surface changes.

## Online co-op v25 — independent airborne surface transition

Keep native P2 takeoff base independent, use original native movement and gravity, actual candidate terrain floor for falling/landing, airborne steep traversal only when above surface, conservative validated safe-anchor fallback for rejected landing. Original grounded guards unchanged. New fixture chooses actual native lower landing route, one starting placement then actual controller jump and fall. C harness/sanitizers/Python tests pass; live qualification pending.

v25 native jump PASS: actual original lower route start floor -1774, native directional jump through steep triangle with fixed base, actual fall state49 base -2184, natural landing state37 on native new floor -1514 (1450 horizontal, drop260), no rejection/fallback, HP255/255 and no lives lost. 116/116 native sampled hashes, 2 stages, driver/peers exit0. Prior v24 grounded regression running.

v25 grounded regression PASS: actual input-only route4500, 3 native slope stops at -2194, reverse540, 120/120 matching digests, 3 stages. Ordinary build excludes diagnostics. Next native automatic drop/ledge and region traversal, then broader obstacle/campaign integration.

## Online co-op v26 — automatic ledge fall and campaign identity audit

Adapt original Level01 lower-step threshold (>128), state33 falling animation and private initial gravity/drift from the actual native pose. Validate prior floor, original code and clip, use native candidate floor, keep prior movement/steep/upward guards and personal state. Strict C harness/sanitizers and 11 Python tests passed, live fixture pending. Added read-only overlay anchor audit across 20 locally owned PS-X EXE files: 99 uniquely matchable Level01 code anchors, none at same PCs in the other ten main levels. Level02 has 9 exact shifted anchors and 29 unique instruction-shape candidates; candidates need individual contract review. Bosses need separate qualification. No gameplay support outside Level01 is claimed.

v26 native ledge PASS: actual P2 directional Up+Right (no jump), original slope start floor0, entry state33/base5/native floor208 at4730, continued after releasing buttons, nine gravity samples, natural state37 landing on original floor1904 at4757, no rejection/rollback, both HP255 and lives unchanged, P1 remained at start. 115/115 matching canonical samples over0..4768, stages27/28 matched, processes/driver exit0. The P2 was outside original P1 camera view; independent view remains a gate.

Ordinary v26 executable rebuilt, fixture marker absent and diagnostic driver refused ordinary build (exit2, no output directory). Next: independently cross native region30→31 with actual input, then solve player-local cameras/visibility and port verified gameplay to subsequent overlays. Online co-op remains the only priority; no cosmetic changes.

## Online co-op v27 — independent native camera target and region traversal

Exact Level01 CAMERA.BIN loader/trigger and resident table identities identified. Per-P2 own validated camera region/first matching type0 target (yaw/pitch/distance), previous target persists when no match or another special trigger is found, no original camera/world mutation. Native P2 region-crossing diagnostic uses actual resident height/normal and real directional input. Strict owned-camera harness, ASan/UBSan, 11 Python tests passed. Live fixture pending. Pinned PSXRecomp already supports a sandboxed peer-local OpenGL render transaction; next use actual original camera smoothing, matrix and terrain/body draw boundaries, not different canonical states. No peer-local rendered view claimed yet.

v27 native PASS: actual P2 Up input crossed from region30 to31, moved 1260 horizontal units, and reversed back to30. Native P2 region30/slot1 camera target8700 distinct from original P1 target8600; persisted in empty region31 and reacquired on return. Fresh native body/attack anchors on both sides, P1 stayed region30, HP255/255, no life loss. 117/117 matching canonical hashes over0..4832, stages30–32, both peers/driver exit0. Ordinary binary excludes diagnostics, refuses fixture driver. Next: own P2 native camera smoothing/origin and actual peer-local draw-only render through PSXRecomp's sandboxed GL API. Only desired camera state tested, not a separate image.

OpenGL startup smoke PASS on ordinary v27: two actual hidden dual-raster clients reached sim131 with identical five boot digests (0..128). Headless OpenGL presenter feasible without a display server. No local render transaction/camera image yet.

## Online co-op v28 — independent native camera pose and isolated rendering

Private deterministic camera yaw/pitch/distance smoothing, P2 center and origin via verified native trig/rounding added; no original P1 camera or input mutation. Strict owned-code/camera harness and sanitizers plus 11 Python tests passed. A separate experimental renderer fixture uses the original pre-flip hook, native terrain/body draw and framework local-view transaction under OpenGL; only local seat2 attempts it, restoration verification enabled. Actual dual-GL gameplay test pending. Do not equate private camera coordinates or a limited native draw with a full independent gameplay camera.

v28 native dual-GL PASS: P2's own original trig camera origin(-42536,-3309,34050) produced actual native independent image at4775 after moving into region31. Original terrain96 packets, body304 packets (P2 model12152 bytes); P1 canonical view culled P2. Seat2-only native 320x240 renderer transaction committed, private canonical before/after digest2590a7dd identical, verification enabled. Actual return to region30; 117/117 matching authoritative samples over0..4832, 3/3 stages, both peers and strict driver exit0. Ordinary build excludes incomplete local renderer and fixture; private camera pose is production code. Next repeated complete native local view including dynamic objects/HUD, then camera-relative local controls, campaign. No complete gameplay camera or WAN claimed.

## Online co-op v29 — successive local frames and native HUD

Fixture repeats the isolated second-seat native renderer on consecutive original flips, both native draw buffers, freshness/tick guards. It separately replays original HUD for alive P2 personal HP/lives/resource within the same render transaction, validates native sprite/scratch packet links, and keeps ordinary build free of incomplete local renderer. Strict C harness/sanitizers +13 Python tests passed; live GL sequence and HUD pending. Static object audit maps the original 166 3DOBJ.BIN slots, resident tables and draw-only native tail 0x80041A68–0x80041BD0 (22 real objects near previous test endpoint); next add those original world models without duplicate collision/audio.

v29 native dual-GL evidence: 22 consecutive P2-only views sim4772–4835, alternating the two original 320x240 buffers, original terrain/body and 7 HUD packets per completed frame; all local before/after hashes unchanged. 117/117 matching canonical samples (0–4832) and three matching original region stages; P1 remained region30 and zero local views. Framework verified 22 restores, zero mismatch/leak/watchdog/abort/nesting repair. Strict driver initially exited1 on a BUSY snapshot of an in-flight 23rd attempt (22 completed); archived completed-frame/canonical evidence was independently verified. Fixture now caps exactly20 attempts and waits for 20 result records before non-BUSY final stats. Clean repeat pending. Cloud software GL pass avg134.738ms, no real-time performance claim. Ordinary binary builds and rejects fixture driver; no incomplete replay enabled. Next static/dynamic original draw-only layers, independent camera-relative input, all levels/bosses and joint progression/saves/menu/WAN.

## Online co-op v30 — original static draw-only layer

v29's first bounded repeat accidentally selected ordinary pickup/heal/checkpoint fixture, verified stages0,1,2,4,5,6,7 and 121 matching samples through4960; not a camera rerun. View fixture now implies region fixture at compile time. P2 native static-object replay selects only original direct-to-draw dispatch entries and default type24, from actual visible regions and resident data, native radius and screen culling, original mesh function, guarded packet budget and ordering-table submission, GTE stack balance; special interaction-bearing types excluded. Strict C harness/ASan/UBSan and 14 Python tests passed, live dual-GL view pending. Ordinary build excludes incomplete local view, fixture refusal verified. Read all11 original 3DOBJ.BIN tables, same 36×868 disk layout but 5114 slots and up to type50; per-overlay exact code/type validation still required. No full native camera, full campaign, bosses, WAN or production Windows co-op claimed.

v30 native dual-GL PASS: strict driver and both peers exit0; 117 matching canonical hashes (sim0–4832), original P2 region crossing and reverse (3 stages), zero P1 local views, exactly20/20 consecutive P2-only views with 20 origins, both native buffers, 20 per-view original HUD chains and 79 cumulative static model draws (3–4 per view; 382 native static packets). Every local before/after digest unchanged; framework stats 20 attempts=20 committed views=20 restores, zero mismatch/leak/watchdog/abort/nesting repair. The v29 bounded test concern is resolved in v30. Cloud software GL 141.172ms avg local pass, no performance claim. Special-handler and dynamic-world objects not yet drawn; ordinary build excludes experimental local rendering. Next dynamic original objects/enemies/platforms/pickups, camera-relative control, overlay migration and end-to-end progression.

## Online co-op v31 — original shared pickups in local view

Native original pickup draw-only path isolated: current shared state0 only, resident original position/rotation/scale, actual native BODY_DRAW, bounded leaf-model/packet/stack guards; no second rotation, cooldown, pickup, score, particle or sound update. Added real region31/slot0 collection fixture showing the active item then canonical consumption (both personal stocks +1 and shared tally once), with 32 bounded local frames and strict visible-before/absent-after evidence. Strict C harness/sanitizers and Python14/14 pass, ordinary fixture exclusion verified; live dual-GL test underway. Type2 enemy draw boundary mapped (0x8001C770); future per-enemy native pose capture avoids replaying AI. Full dynamic view and full campaign not yet qualified.

v31 initial live partial pass: 12 completed native P2 pickup model views (four original packets per view), unchanged private digests and 116/116 network samples through4800, original region stages passed. Chosen region31/slot0 was actual state1, so strict collection test stopped; did not force availability. v31b selects an original active drawable item from actual per-ID native model logs, sends test-only canonical P2 selection, validates slot and expected per-player/shared grants, requires before and after for that same ID, caps48 views. Strict C/Python/sanitizers and ordinary fixture rejection pass, repeat live underway. Native static special-handler draw-tail review documented for next stage. Remote rotations/cooldowns and particle visuals remain separate; full co-op not ready.

## Online co-op v32 — remote initial pickup availability

Native original loader sets all pickups state1, initial timer1 except type5=80. Original P1 region pass processes readiness, which left untouched remote P2 items state1. Added guarded canonical state1/timer1→state0/timer0 for real type0/3/4 slots within native P2 radius outside P1 visited regions, after the current contact phase, no grant or revival, native delta1, no solo/pause changes. Exact owned original loader/timer identities, harness on real region31 slot0, ASan/UBSan and Python14 pass; ordinary fixture refusal verified. Live v32 guard requires both peers activate the same original remote slot once and before/after model proof; pending. No new unrelated feature.

v31b full native live PASS: 119/119 shared checks (0–4896), four stages, 48/48 consecutive native P2-only views with original HUD/static layers. Actual ID968 region30/slot8 type0 rendered in12 prior views, exactly one canonical seat2 grant at4812 (both stocks1, shared1), same item consumed and absent in35 subsequent views. Both peer processes and strict driver exit0, no local state mismatch/leak/watchdog/abort/nesting repair. v32 remote readiness live qualification still running.

v32 live gameplay/local-render PASS, strict original driver shutdown false rejection: six matching native remote initial timer transitions (including ID992 region31/slot0 at4725), same previously unavailable original model rendered in12 views, exactly one canonical seat2 pickup4812, state2/shared1/stock1/1 at4814, absent in35 later views. 119/119 network samples0–4896, 48/48 completed verified local views4775–4916, both buffers and all local digests unchanged; separate actual damage records P2 255→231→207 with P1 255, original local HUD shows each private HP. No frame restore errors. Driver exited1 only because instantaneous normal canonical GPU BUSY status despite all48 transactions completed, clean shutdown unqualified. Independent retained evidence gates passed; corrected stats validator tests actual reports and rejects incomplete/mismatched runs, Python15/15. Ordinary v32 includes canonical remote readiness fix but excludes experimental local renderer. Next special/static models and actual native enemy/platform draw capture, remote item rotation, further levels/menus/saves/WAN.

## Online co-op v33 — original enemy model pose capture/replay

Fixture-only seat2 capture from real native type2 BODY_DRAW edge0x8001C770, exact original per-enemy slot, root/model/child-tree, XYZ/light/pose snapshot, bounded graph/vertex/face/map validation, no AI/animation/collision step replay or canonical output writes. Native original model replay under independent camera with fresh live resident slot, original light, OT packet/stack guards; host presentation cache reset per session and omitted from ordinary binary. Strict C harness/sanitizers/Python15/15 pass, ordinary fixture refusal verified; live test retains v32 checks and requires actual enemy region25/slot1 native model rendered >=3 views. Live underway; other enemy types, dynamic platform and full campaign remain pending.

Read-only v33 follow-up platform census: all11 original PLATFORM.BIN prefixes valid, 1141 placed slots, native Level01 loader stride964, additional8064 suffix in L01/L10/L11 (unreviewed). Exact native platform draw edge0x80042330 and animated type0/1 enemy wrapped BODY_DRAW edge0x80054A54 mapped for later, no duplicate gameplay/animation. Python18/18. Full dynamic rendering pending.

v33b corrects signed original root address (LUI 0x8009 + signed ADDIU0xC9F0 -24 = 0x8008C9D8), adds actual-owned-instruction address assertion and per-guard diagnostics. Strict C/sanitizers/Python18 pass; corrected live run underway; initial wrong-address fixture cannot qualify enemy capture.

Initial v33 actual run: both peers exit0, previous v32 119 canonical/48 local/4 stages all passed; enemy gate correctly failed because wrong root guard rejected capture. v33b corrected root and live rerun pending.

v33b actual native dual-GL PASS: both peers and strict driver exit0, 119/119 canonical checks0–4896, 48/48 consecutive P2-only views, all previous shared/item/HUD/static evidence. Two nearby actual type2 slots had fresh captures every frame (zero stale); original enemy ID401 region25/slot1 emitted native model packets31 frames4826–4916, capture age3, actual one-node model. The same actual enemy dealt two native hits only to P2, both peers agree HP255→231→207 and P1=255. Framework exact48/48 restores, no digest mismatch/leak/watchdog/abort/nesting repairs. Python18/18 and actual campaign platform census1141 slots. No production local view or full dynamic campaign claim. Next animated type0/1 wrapper, killed enemy removal, platform render/physics then remaining campaign/menu/save/WAN.

## Online co-op v34 — native animated enemy poses

Fixture-only capture at original animated actor wrapper BODY_DRAW return0x80054A5C for native type0/1, with exact owned caller and actor address checks, resident root/lighting/heading, original animation node pose snapshot and guarded original draw-only replay. Separate test-only placements near real Level01 enemies ID400/type0 and ID224/type1, using actual ground and canonical region settling, no forced enemy state or grants. Strict gate requires multiple native model draws and changing pose hashes for both, exact local restores and matching canonical digests. C harness/sanitizers/Python18/18 passed; ordinary binary excludes fixture/replay and refuses diagnostic driver. Actual native network GL test in progress. P2 remote autonomous type0/1 AI/gameplay, moving platforms, broader overlay integration, full campaign, menu/save and WAN qualification remain pending.

Campaign migration preflight extended to the literal identity checks and direct owned CUE. 171 Level01 exact identities including all60 literal guards, 17 named ambiguities/non-code/unmatched hashes; 14 original main/boss programs audited. Other main levels 24–26 unique exact shifted anchors and 37–60 unique shape candidates; bosses 11 exact shifted and 4–8 shape candidates. No same-PC matches outside Level01. Candidates are not safe to activate without native contract review. Python21/21.

Named guard follow-up resolves duplicate native instruction sequences by explicit source-authored PC, expanding the original Level01 census to 185 exact identities, only four non-code/other hash items unclassified. Python22/22. No cross-overlay activation claim.

v34a live partial result: both native peers exit0, matching stages40–43, 124/124 canonical digest samples, 40/40 private camera restores with no mismatch/leak/abort. Actual original type1 ID224 rendered 20 frames, 6 nodes and 12 distinct native poses; type0 ID400 never had fresh captured pose, strict driver correctly failed. Original translation-track code at0x80054170..0x800541CC proves native animation may displace final root from initial resident position. v34b guards exact wrapper base input against resident coordinates, bounded translated root, hashes native translation with rotation pose and adds exact native identity checks/diagnostics. C strict/sanitizers/Python22 passed, diagnostic segregated from ordinary executable. Corrected live rerun in progress.

v34b actual native dual-GL PASS: 124/124 matching canonical digests0..5056, four matching stages, 40/40 distinct seat2 original terrain/body/HUD world renders and exact restores, zero mismatch/leak/watchdog/abort/nesting-repair. ID400/type0 original four-node model fresh on all20 first-phase views, 8 visible draws and 8 distinct native poses (12 originally culled); ID224/type1 original six-node model rendered20/20 second-phase views, 12 distinct poses. Both game peers and strict driver exit0. Original type1 P1 damage255→231 while P2 remains255, no remote type0/1 interaction proof. Campaign census now188 exact Level01 guard identities. Ordinary build still excludes experimental local replay. Remaining critical work includes native platform/obstacle view and interactions, remote type0/1 targeting/damage/kill, remaining overlays, campaign/save/menu/WAN/Windows. No secondary improvements.

## Online co-op v35 — original platform/obstacle presentation

Fixture-only native draw tail from original live platform positions/rotations/flags/type0 model, exact original Level01 loader/draw/math identities, 17-slot census and guarded native radius/projection/model-tree/OT/stack. No replay of original mixed movement, collision or audio routine. Per-view resident table signature must remain unchanged, plus framework's existing complete restores. Retains actual animated-enemy test and requires repeated visible native platform packets from original region25 IDs800..803. C strict/sanitizers/Python22 passed; ordinary build excludes the fixture. Actual two-native-client GL run in progress. Platform gameplay/collision, remote type0/1 enemy gameplay, cross-overlay migration, campaign/menu/save/WAN/Windows still pending.

v35 native dual-GL partial result: 124/124 canonical samples, 40/40 exact local restores, both peers exit0, original enemy animations remain qualified; all40 platform-table signatures unchanged. No visible platform packets from enemy-focused camera placement, so strict driver failed new platform gate. No platform visibility claim; dedicated actual platform fixture next.

## Online co-op v36 — dedicated original platform support prototype

Fixture-only native matrix and model-vertex polygon contact using existing canonical mechanism pass entry/exit. Snapshot native slot positions, query actual post-update surface, private P2 support/carry/y and original vertical boundary; P1 root and ground plus platform table checked unchanged by query. Same-tick platform polygon preference in private ground query, no duplicate platform simulation. Actual platform-focused test avoids prior enemy camera, with initial nearby safe terrain and P2 positioned on original polygon center. Strict C/sanitizers/Python22 passed, normal binary excludes experimental support/replay. Dual-native-client targeted test underway; remote-only platform update, walking off/jump/landing and other campaign elements remain pending.

v36a real native static platform evidence: actual ID802 visible in all48 private camera frames, 48 exact restores/table hashes, 122/122 canonical samples0..4992 and 60 matching consecutive private support events4817..4994 with P1 root/ground unchanged. Both game peers exit0; one trailing event due shutdown. Strict full test failed stage46 because native slot was stationary (all delta0/0). This qualifies static platform model/standing only, not moving carry. v36b samples actual original native motion tracks and selects genuine varying X/Z translation, safe actual approach and real polygon target. C strict/sanitizers/Python22 and production fixture refusal passed; real targeted moving-platform run in progress.

v36b actual original track sample confirmed native moving ID771 mode2 (X0→-61), ID770 mode5 (0→-34), ID583 mode3 (0→-77). Narrow same-region safe-ground selection failed before any platform placement/visible frames, strict test rejected. v36c expands only diagnostic safe-ground search to adjacent terrain regions and ~5200 units, keeps real moving target, native region/camera settling, unchanged original world and strict carry/visibility gate. C/Python22 passed, ordinary excludes test features, corrected dual-native-client run underway. Static platform support/render remains real v36a evidence; no moving carry proof yet.

Cloud workspace recovery: exact GitHub v36c source blobs, pinned native kit/framework/UI/network deps and authorized original disc/BIOS restored and hash verified. Original native boot code generated8 shards/402 dispatches; native link successful; C strict/Python22 passed and v36c real rerun started. Prior v36c lost logs/nonzero exit cannot qualify gameplay. Added private one-shot Linux recovery script and sanitized evidence receipt, read-only actual original platform approach census: 365/368/281 conservative safe terrain candidates for native moving slots583/770/771 respectively (native query remains authoritative). Python28/28.

## Online co-op v37 — P2-only canonical moving platform prototype

Fixture-only native world-clock phase and actual original track translation, only reviewed type0 modes2/3, P1 outside radius and P2 inside, original phase/XYZ dedup and one canonical update; actual P2 polygon support/carry and private view are separate. P1 root/ground checked unchanged, original mode4/5 effects excluded. Dedicated P2-remote target uses original native terrain/camera, returns P1 to its original safe spawn, requires actual remote target movement/carry/model evidence and matching canonical state. C strict/sanitizers/Python28 pass, ordinary excludes experimental support/replay. v37 fixture built, waiting for recovered v36c live rerun before running v37.

Recovered v36c actual moving platform ID771: both stages45/46 completed, 20 matching support events, 14 actual nonzero carries, P1 unchanged, HP255/255, 119/119 sampled canonical digests. Native target model shown in19 successful second-camera frames; first flip after diagnostic teleport refused stale view, 20 exact restores/no mismatch/leak. Strict combined test exit1 for 19/20 completions, no clean shutdown qualification; actual support/movement evidence retained in sanitized receipt. v37a invalidates diagnostic pre-teleport camera, strengthens private view digest/table gates; ordinary excludes fixture, C/Python28 pass, remote-only actual two-client run underway.

v37a actual native dual-GL PASS: platform771/mode2 P2 alone while P1 at original safe spawn region30 outside native radius; 20 matching remote-only phase/XYZ updates, 20 actual original support events, 14 nonzero carries, both HP255, P1 root/ground unchanged. 19/19 target native second-camera frames/restores, no mismatch/leak/abort, 119/119 sampled canonical digests0..4896, both stages and peer/driver exit0. Receipt retained. Native phase63 reached in shutdown tail; phase0 reset changes X by1228 (> conservative1024 bound), no full-cycle wrap proof. Next review original wrap/landing/jump/other platform modes and remote enemy interactions before any production enablement; full campaign/menu/save/WAN/Windows pending.

v38: exact native phase63→0 guarded discontinuous reset for reviewed type0 modes2/3; only admit an above1024 change when the old canonical position exactly matches the actual native phase63 translation, both samples bounded, same region/radius. Dedicated real two-peer test now requires full64 consecutive target updates with phase and XYZ continuity, exact large reset, support/carry and private view invariants; no forced actor carry on reset. C strict, ASan/UBSan, Python29/29, ordinary build excludes diagnostics, refuses fixture test exit2. Actual full-cycle qualification pending. Original campaign platform census1141 active entries; type0 modes0..7 counts211/72/49/58/15/41/21/76; other type-specific selector namespaces require separate review. No production enablement, no secondary features.

v38 live partial: actual moving slot771/mode2 completed64 continuous original phase and XYZ updates 40→63→0→40, exact +1228 reset at4886, both peers matched. 23 support contacts,14 real carries until4883, no forced carry on reset; both fixture stages, HP255/255 and 123/123 sampled canonical digests0..5024. Underlying actual floor2900 after reset exposes private snap instead of native support-loss fall; one second-camera frame4889 failed (47/48 success, all48 exact restores/no mismatch/leak). Strict driver exit1, no clean shutdown qualification. Evidence `coop/evidence/v38-cycle.json`. Next reproduce original P1 falling behavior at lost support and implement/qualify private P2 drop/fall/landing (and camera), not just move the world platform.

Receipt independently confirms native track full_cycle=true and phase_xyz_continuous=true; fixture full_pass remains false. Python30/30.

v39: guarded private idle platform support-loss fall entry uses exact previously supported floor and actual native ground sample lower by>128, original state33 and first +5/counter1 before native pose. Distinct test-only `--platform-fall` fixture places both at actual native current polygon center, original P1 gameplay used as reference, requires six matching real fall steps and privately restored camera. C strict, ASan/UBSan, Python34/34; normal build excludes all fixture features and refuses fixture driver. Live result pending. None of landing/death, nonidle loss, failed scan discrimination or production support claimed. New semantic original overlay audit finds two connected -128 drop/class/counter candidates in all eleven retail main levels, zero in dedicated bosses; no runtime hook migration.

v39 reference result corrects v38: original mode2 phase mask is127, not63 (MIPS branch delay mask63 is taken only for modes4/5; other modes execute subsequent mask127). Native platform771 phase41→127→0→5:93 matching two-peer samples with both original P1 and P2 supported and exact same X/Z/floor,58 nonzero carries,48/48 restored private frames,125/125 canonical digests0..5088, both processes exit0. No native fall occurred; fall fixture exit1 intentionally, v38's asserted 64-phase cycle was wrong. Receipt `coop/evidence/v39-reference.json`. Prioritize correcting remote actual128-phase original cycle before fall.

v39a corrects native MIPS mask delay-slot rule: mode2/3 period128 and modes4/5 period64, guarded track sampler limits and exact wrap127→0; old artificial phase63→0 rejected. Actual owned code opcode/target/mask checks added. Idle fall only when actual former polygon is proven to exclude P2 (not failed query), class0 idle. Dedicated remote native test requires128 consecutive per-phase updates/continuous support both directions, smooth wrap, zero artificial drop and private camera up to128 frames. Independent original P1 reference comparison in receipt. C strict/ASan/UBSan and Python35/35, ordinary excludes diagnostic markers and refuses driver. Revised v38 receipt explicitly superseded. Live corrected result pending.

v39a strict native dual-GL PASS: platform771/mode2 true128-step cycle40→127→0→40, smooth wrap5078,128 matching original remote-only updates and128 exact same-tick supports,88 nonzero carries both directions, no artificial drop, HP255/255/P1 unchanged outside native radius. 93/93 original P1 reference phase X/Z/floor comparisons exact including64/127/0. 127/127 private camera target draws, all restores, no leaks/mismatch,129/129 sampled canonical digests0..5216; both processes and driver exit0. Receipt `coop/evidence/v39a-nativecycle.json`. Additional semantic phase branch/store audit finds six candidates across Levels1/4/7/10/11, not identical in six other levels/bosses; Python37/37. Next actual slot583/mode3, mode5 event logic, legitimate jump/leave/fall/landing. Only experimental Level01 scope qualified, no production/whole campaign/online WAN/windows claim.

v40: restored identical original inputs and45 source/evidence files from v39a, verified pins and regenerated actual native code (8 shards/293161 lines/402 dispatches). New mode3 slot583 fixture selects native geometric candidate region19, validates original ground/camera, runs actual native P1/P2 shared-reference cycle and P2-only remote cycle within one boot; require 128 successive reference contacts with exact X/Z/floor, 128 remote phase/contact pairs & original phase-by-phase reference comparison, original private camera, no artificial drop. C strict/ASan/UBSan, Python38/38, ordinary build excludes diagnostics and refuses driver. Live result pending.

v40 strict native dual-GL PASS: actual original slot583 mode3, 128-phase native P1/P2 shared-reference cycle and 128-phase P2-only cycle in one boot; all128 continuous contact/phase and same-run exact P1 X/Z/floor comparisons,88 nonzero carries per cycle, smooth wrap5462, HP255/255, no artificial drop. 127/127 private camera target draws/restores,141/141 sampled canonical digests0..5600,3 stages and both peers/driver exit0. Receipt `coop/evidence/v40-mode3.json`. Next original mode5 slot770 event-bearing phase-zero branch (type11 shared effect record; original event capacity and ordering must be verified), real jumps/leaving/landing and remaining gameplay. No production enablement, full campaign, WAN/Windows or secondary features claimed.

v41: original mode5 slot770 period64 effect-bearing fixture, guard exact native type11 phase-zero append fields and shared original consumer order (0x80021A7C before existing actor hook). Original reference and P2-only safe-ground cycles in one boot; exact phase position, one event per path, preserved queue prefix, conservative count<16, native post-consumer lifetime/compaction comparison and restored private platform model. C strict/ASan/UBSan and Python39/39, ordinary excludes diagnostics/refusal exit2. Actual live run pending; no mode5 standing, private effect-render, full queue capacity or production claim.

v41 actual partial:64/64 original near-P1 and remote mode5 phase positions matched, actual native and P2-only phase-zero type11 shared record exactly once at4886/5078 (duration0/flag1/count0→1), original native consumer removes same tick count0.129/129 canonical samples,3 stages, both peers exit0,63/63 camera restores; target770 excluded from chosen safe-ground camera, strict driver exit1. Receipt `coop/evidence/v41-mode5.json`. Next re-place P2 at actual native platform polygon after reference to prove standing carry + target draw; shared one-shot effect already proven. No private effect visual claim.

v41a: actual mode5 P2 center placement after original near-P1 reference; preserve proven event append/consumer logic; require64 matching same-tick target contacts and displacement, original phase comparison, visible target native model/restore. C strict/ASan/UBSan, Python39/39, ordinary fixture refusal. Actual retest underway. Original type11 effect duration0 consumed same frame; private effect visual replay remains separate.

v41a strict native dual-GL PASS: actual mode5 slot770, 64/64 original near-P1 vs remote phase positions and64 exact same-tick native standing contacts/61 displacement carries, no artificial drop; original and remote effect type11 exactly one each and identical native duration0/flag1/count0→1→0 consumer outcome (4886/5078). 63/63 target original-model P2 camera frames and restores,129/129 canonical samples,3 stages and both peers/driver exit0. Receipt `coop/evidence/v41a-mode5.json`. Actual independent effect visual not yet qualified; original static category lookup488 exceeds native draw switch, runtime confirmation needed before any replay. Next actual controller-driven jumps/landing/true support loss, remaining game mechanics and campaign. Still fixture-only, not production co-op or WAN/Windows.

v42: restored48 repo sources/evidence and identical authorized original inputs, fresh pinned original native build. Actual mode2 platform771, shared original P1 jump reference with P2 standing then isolated remote P2 jump, real controller Cross press/release per actor at original phase52 near stationary plateau, state14→48→28/vertical base/fall counter/support/actual platform landing, private view during jump. Original code branches support on falling counter GP+2B4 (not visual state14), so current private jump contact may differ; receipt independently checks support timing and relative XYZ if phase aligned. C strict/ASan/UBSan, Python40/40, ordinary fixture refusal. Actual runtime test pending, no jump/landing claim yet.

v42 live partial: P1 and remote P2 real Cross standing jumps and native platform landing both succeeded,18 exact vertical state/base/fall-counter samples,18/18 private camera restores,132/132 canonical samples,3 stages and driver/peer exit0. Independent receipt full_pass=false because P1 retains native standing platform contact during state14/first48 while P2 prematurely rejects it; phase offsets one due pad timing. Receipt `coop/evidence/v42-jump.json`. Fix original base contact before active fall and requalify; no whole jump pass claim.

v42a: original takeoff animation uses world base and still carries while native fall counter inactive; private platform helper now matches strict |base-platformY|<101 for jump clips, zero fall counter, actual current polygon; fall/landing unchanged. Original exact contact/transition code guards and C tests added, Python40/40 and ASan/UBSan, normal fixture refusal. Same P1/P2 real pad retest with reference takeoff phase alignment, exact contact timing and phase-relative X/Z if aligned, original drift diagnostics and read-only native mode5 category. Live result pending.

v42a actual partial: same-phase54..71 controller jump, all18 P1/P2 vertical state/base/counter and support timing matched, actual platform landing HP255/255,18/18 restored views,132/132 canonical samples,3 stages/peer exit0. Strict driver exit1 only because original P1 residual -2 horizontal units during state48 falling vs P2 no drift. Native 16-root-delta average and truncated15/16 fall drift source identified; next independent private history and actual exact retest. Receipt `coop/evidence/v42a-jump.json`. Actual runtime mode5 category488/488 outside original0..4 draw switch, so no native Level01 type11 visual draw to reproduce; shared event remains verified.

v42b: independent P2 original 16-step signed root-motion history and standing-fall drift, bounded/once-per-tick and reset on placement/respawn, guard original instructions. Uses native terrain/platform checks, does not copy P1 velocity. Strict C, ASan/UBSan and Python40/40 passed; both fixture and ordinary build succeeded and normal fixture refusal exit2. Actual strict native dual-client jump parity run in progress. No production enablement.

v42b live partial: repeat 18/18 native phase/vertical/base/fall/support samples and both landings, HP255/255, 18 restored local views,132 sampled matching canonical digests and both peers exit0. Strict same-phase horizontal motion failed, driver exit1; private drift zero. Receipt `coop/evidence/v42b-jump.json`. Identified malformed first original anchor digest, corrected v42c and verified all five loaded anchors plus corrupted-byte fail-closed test, C strict/ASan/UBSan/Python40/40, both builds and ordinary fixture refusal. Native v42c retest underway.

v42c strict native dual-GL PASS: true independent controller jumps on moving platform771, exact phase54..71,18/18 vertical/base/fall/support and relative X/Z samples; both land at X=-34859 Z=21585 floor-47, HP255/255. P2 native-history mean independently matches original reference during falling (-3,-2,-2,-1), with identical -1 X moves at phases66/67.18/18 local camera restores,132/132 matching canonical samples0..5312,3 stages, both peers and driver exit0, independent receipt full_pass=true (`coop/evidence/v42c-jump.json`). Next real directional jump/departure and terrain landing, genuine support loss/fall, remaining gameplay and overlay coverage. No production enablement, full campaign, WAN/Windows or non-coop features claimed.

v43: restored exact v42c inputs and52 repository source/evidence blobs; fresh pinned native game build. Isolated directional departure on actual moving slot583 toward native walkable terrain; selects original native height/normal/camera-validated corridor, actual P1 and P2 pad inputs, no forced movement after initial placement. P2 uses fresh own canonical view heading in new independent-camera fixture. Strict C/ASan/UBSan and Python41/41 passed; fixture and ordinary build, fixture rejection exit2. Native dual GL test in progress. Read-only 13-action/history anchor audit across11 main overlays and3 bosses confirms no other overlay same-PC exact; unique shape candidates are not verified hooks. Durable `coop/evidence/v43-motion-migration.json`. No release claim.

v43 native partial: original P1 controller-driven departure, 15 peer-matched samples, actual support loss phase115, falling state49 and original ground state37 landing (X=-32550/Z=13617, floor4, normal=-4096), P2 stayed supported, HP unchanged. P2 path not reached because diagnostic P1 relocation before landing clip finished caused subsequent native drift; actual strict fixture failed at stage47. Receipt `coop/evidence/v43-depart.json`. v43a waits for native settled state0 before relocation, aligns actual P2 input phase with observed original reference and fresh view yaw; strict C/ASan/UBSan/Python41/41, both builds and ordinary fixture refusal. Retest underway; no claim of dual directional success yet.

v43a actual partial: P1 15 samples native terrain landing then natural24-tick idle settlement, P2 actual forward takeoff phase111, ten matched samples through state49 and support loss; P1 autonomous native idle state3 moved slightly and strict fixture stopped. 147 matched canonical samples,10/10 local view restores, peer exits0/driver1. Receipt `coop/evidence/v43a-depart.json`. Original state1 steering adds 16 units via actual native trig; postpose comparison confirms missing P2 steering independent of prepose sample timing. v43b guarded experimental steering, draw-edge postpose comparison and original idle-variant isolation (no native input, personal health unchanged, bounded idle animation). Actual anchors, strict C/ASan/UBSan and Python41/41, both builds/refusal exit2. Live retest underway.

v43b native functional directional departure PASS: both actual independent 15-step jumps from moving slot583 land at genuine native region19 floor4, normal-4096, HP255/255. All15 vertical/base/counter/contact samples equal,8 P2 native steering steps,30 paired postpose samples, neutral host,16/16 local views,137/137 canonical samples, peers/driver exit0. Receipt `coop/evidence/v43b-depart.json`. P1 phase111..125 and P2 phase112..126 differ one, exact horizontal parity not claimed: relative difference -13 before landing→+77 on landing, revealing extra90 private forward travel on native landing tick. Next fix collision before state49 forward travel and exact aligned retest, other overlays and remaining mechanics.

v43c: guarded original current-floor collision before state49 forward travel; no extra90 on landing, retain standing/ledge drift. New strict phase-normalized postpose comparison subtracts actual native carry, checks complete paired native state/base/counter/support and heading, raw same-phase parity. C strict/ASan/UBSan, Python43/43, two builds and ordinary fixture refusal. Actual GL retest underway. Semantic campaign audit maps original nine-frame/-410 forward transition for each of11 main overlays and two actual current-floor landing candidates each, state49 in1/2/3/10 and state51 in4/5/6/7/8/9/11, counter reset0 in Level01 vs -100 elsewhere; boss programs separate, no/runtime hooks installed. Evidence `coop/evidence/v43c-forward-migration.json`.

v43c strict native dual-GL PASS: both actual independent directional departures from slot583, same phases110..124 and heading1024,15/15 exact state/base/counter/support and postpose relative X/Z,10 same-tick native carries,8 P2 native steering steps, exact phase-normalized motion, zero final relative X discrepancy. Genuine ground landings floor4/normal-4096, identical final postpose X=-32480/Z=13617, HP255/255, neutral host, no fallback.30 paired postpose samples,15/15 private view restores,137/137 canonical samples,3 stages, both peers and strict driver exit0, independent receipt full_pass=true `coop/evidence/v43c-depart.json`. Next real walking departure/support loss/fall and remaining gameplay/overlay migration. No production, full campaign, WAN/Windows, or secondary features claimed.

v44: isolated native real directional-only walking off actual moving platform583, original class2 strict >256 threshold and state33 +5 entry, independent 16-frame native drift history. Defer platform loss until actual former transformed polygon excludes actor on native collision tick; no artificial drop. First five actual unsupported fall samples and paired post-pose checks; landing/fatal outcome not yet qualified. C strict/ASan/UBSan, Python45/45; fixture and ordinary build/refusal exit2. Native dual-GL run in progress. Semantic class2 drop audit identifies exactly2 per main overlay (22 total), actual state8 class2 all11, none in bosses; no runtime cross-overlay hooks installed. `coop/evidence/v44-walk-migration.json`.

v44 actual partial: both direction-only walk offs observed; actual P2 class2 unsupported fall5 exact base37/57/102/182/307, original P1 two fall samples before P2 steep-surface fallback rejection.129 matched canonical samples, actual test stopped after user requested architecture pivot, exit130, receipt `coop/evidence/v44-walk.json`. No full fall/landing claim; do not extend one-off private physics.

v45 original-controller architecture pivot: native co-op precedent MegaManX4Recomp MIT pinned4cd9fd9, temporary actor projection and original controller invocation. Static actual original actor-controller candidates across all11 main overlays,38–43 direct GP write fields/14–17 callees (Level01 exact ACTOR_UPDATE8002ACC0,39 direct write fields); 3 boss programs separate. Isolated disposable native-context fixture projects actual P2 private body/input and invokes actual original controller; snapshots/restores main RAM/scratch/private arena and CPU, blocks/reports unknown device callback access, no persisted playable actor output. Strict C/ASan/UBSan and Python47/47, both builds and ordinary fixture refusal. Actual two-peer probe underway. Migrate toward one native actor implementation with isolated persistent context and single shared world; no more piecemeal private reimplementation.

v45 additional static native pipeline audit: all11 main original overlays have candidate native controller caller and distinct collision wrapper/callee. Level01 original no-support ground wrapper800334A4 at800211A0 calls native collision800335A0; native support branch region-only80033564 at800211B0; original action controller8002ACC0 at80021A98. Evidence `coop/evidence/v45-native-pipeline.json`; Python48/48. Use original pipeline under proper actor projection rather than copied physics; shared world updates once.

v45 strict dual-native original-controller dry-run PASS: real remote Up+Cross at4724, original native ACTOR_UPDATE selected state1/frame0, moved P2 private root +60 X,29 private body words changed,0 P1 body writes,6 GP/31 other main words changed,0 blocked device accesses,4158 uncharged guest cycles. Exact full guest RAM/scratch/private arena/CPU restoration,114/114 canonical samples, peers and driver exit0, independent receipt `coop/evidence/v45-context-probe.json`. This is real original function call with P2 body/input but disposable output only; persistent controller/collision/event context is next. Pipeline audit additionally maps unique original GP/root/body table/pose and collision wrapper candidates across all11 main EXEs; bosses separate. No production full-coop claim.

v46: native persistent actor-context diagnostic. Typed provisional personal field bank and native body retained between calls; original native ground attribute and actual terrain collider then original actor controller run unchanged for P2 under projected input. Exact shared/RAM/CPU restoration precedes P2-only commit. Separate experimental profile, no legacy private pose advancement after activation; 24-step strict peer/continuity/native call gate. Not production-enabled, shared events and platform-support context are not yet routed. C strict/ASan/UBSan ordinary path and Python49/49 passed, ordinary build byte-identical to v45 and diagnostic refusal exit2, actual two-peer test underway.

v46 partial actual:24 matching original actor/collision steps and native states1→49→37→0 including real landing; zero P1-body/device writes, all shared restore checks, HP255,116/116 sampled network hashes, peers exit0. Legacy before-placement callback relocated actor between steps1/2, so strict continuity rejected the route (driver1); receipt `coop/evidence/v46-persistent.json`. v46a disables legacy fixture before-placement and uses actual native3-network-tick cadence. Corrected fixture built and actual retest running; Python50/50. Read-only all11 original source census maps collision GP write widths (14–18 fields per overlay) and 1060 external singleton root-load candidate sites; not target labels or installed hooks. `coop/evidence/v46-context-dependencies.json`.

v46a strict original actor persistent **PASS**: genuine original spawn, P2 real Up+Cross/release,24 consecutive original controller+terrain steps (4724..4793), state1→49→37→0, all23 position continuity edges exact, root -44763/35581→-43425/35581, final native base/floor16, HP255. Every native call counted, zero P1-body/device accesses, full shared-state restoration,116/116 network sampled matches, driver and both peers exit0. Receipt `coop/evidence/v46a-persistent.json`. Next original shared-event routing and production-safe context ownership; no separate physics, no complete campaign/WAN/Windows claim.

v47 original native shared pickup selection diagnostic: original available-item position and native actor state projected for P2 at 0x80045060 and original eligibility edges in the existing once-per-region native routine. Original reward/effect/consumed-state/timer stores remain authoritative; observed native P2 grant credits both personal balances and one shared ledger without a second native P1 grant. Old synthetic P2 post-pass grant disabled in fixture. Real natural spawn jump test underway; strict C/ASan/UBSan ordinary path and Python52/52. All11 source census finds connected root/stock-or-life candidates (only Level01 exact); separate boss contracts pending. Maintain original native input for remaining crouch/roll/attack/use/cycle powerups and original shared world hooks; no rewritten mechanics.

v47 actual partial: persistent original actor24/24 passed again,140/140 retained overlapping sampled hashes0..5568, no original pickup witness on natural jump, driver timeout/exit1; receipt `coop/evidence/v47-native-pickup.json`. v47a batches120 original native steps with actual R1, direction+R1, Square, R1+Square, Triangle/Circle/L1 and explicit one real original item placement after first24 steps; no synthetic grants or separate actions. Extra contact diagnostics report actual original registers and target availability, Python53/53, corrected fixture built and running. Reuse shared native handlers by semantic type, not every repeated object/level.

v47a actual original pickup partial: at4796 genuine real item962 selected for P2 (P1 outside original radius); native grant PC80045920, both peers state2/timer100, stocks1/1/shared1 and ledger3, no synthetic grant. Original R1 state16→17→0 and R1+direction roll50 observed with matching native actor prefix. Second distinct original crystal961 during roll exposed global-one-grant diagnostic error; strict driver1, receipt `coop/evidence/v47a-batch.json`. v47b now maintains one original-witness/commit per slot (not one per session), original P1 grant not repeated and distinct items accepted; 120-step batched retest running. Static original item dispatch-table candidate census five overlays; other six unresolved, no false global type equivalence; Python54/54.

v47b strict batched original actor+pickup **PASS**:120/120 original controller/collision steps, explicit real-object test placement after24 and all remaining continuity edges exact. Actual crouch16, roll50, pickaxe12, all7 additional native input masks delivered; simultaneous R1+Square retained attack12, Triangle/Circle/L1 effects not qualified. Three original different crystals962/961/960, each native PC80045920, state2/timer100, ledger3, independent stocks3/3/shared3. All peer rows match, zero P1 body/device accesses,125/125 canonical samples, peers/driver exit0. Receipt `coop/evidence/v47b-batch.json`; Python55/55. Next original shared checkpoint/switch/enemy/platform event types in the same batched framework; no repeated per-level hand recreation.

Ordinary v47b rebuild and batch-fixture refusal exit2 verified.

v48 world diagnostic: extends one original controller+pickup batch to240 steps; original pickup region list union for actual remote region, exact restore, original native contact visibility/eligibility and original type1 marker state/timer/XYZ commit. Original checkpoint marker ID800 test placement after120, no timer/state seeding. Original isolated native life-debit/checkpoint/health/state-reset spans under existing rollback/cycle guard; simulated death stimulus only, retain P2 result and restore all common state. C strict/ASan/UBSan and Python57/57; actual dual-peer run pending. Static checkpoint and native restore candidate census `coop/evidence/v48-checkpoint-contract.json`. No manual world reset or rewritten mechanics.

v48 strict native world batch **PASS**:240/240 original controller/collision steps, original actions/three stock pickups, real remote marker800 native state1/timer1→0/0 then original grant state1/timer128 by P2 at5088, native checkpoint XYZ -32208/2835/25648. Original bounded native life debit/restore at5102 after explicit diagnostic HP0/away-position seed, exact native XYZ, HP255, P2 lives5→4, P1 HP255/lives5 unchanged,246 native span cycles, exact world/CPU restore. 121/121 remote region list extensions/restores,133 original timer transitions observed,137/137 network checks, peers/driver exit0. Receipt `coop/evidence/v48-world.json`. All11 original checkpoint candidate census now exact semantic state/timer/root-copy: three root-local Y versus eight original vertical-base minus400, Python58/58. No full online campaign or actual lethal damage claim.

Ordinary v48 rebuild and world-fixture refusal exit2 verified.

v49 changes architectural direction: experimental **continuous native-integrated** profile, no fixture placement/seed, with one original world pass, per-tick original controller/terrain transaction, original pickup/checkpoint/respawn hooks, private actor input/stock/lives/HP, original secondary camera/HUD and existing enemy/mechanic/trap hooks. The old fixture tick ceiling and required starting button were removed for this profile. Ordinary build remains separate. Current adapter is Level01-anchored; full native shared-effect routing, platform support, other overlays, boss/saves/WAN/Windows and performance are not qualified. The source-derived manifest `coop/evidence/v49-overlay-manifest.json` identifies constructor, body/root, control and collision, input and checkpoint contracts across all eleven levels; identity windows are hashes only, personal GP field candidates still require runtime mapping. One representative native-handler coverage strategy, no repeated object recreation. Integrated binary SHA256 7c7107dcb2ca2cc5bf391ff7a5b712c6878c385bd29419e1a2e0f25cea70aec2; two-peer real-input qualification in progress.

v49 extended original struct-layout census: adjacent independently located fields and original MIPS access widths corroborate a further 4–6 candidate relocations per non-Level01 overlay, leaving 2–5 unresolved GP offsets per overlay. These are explicitly marked `bracketed_layout_only`, never promoted to semantic certainty or enabled as runtime addresses. Python62/62.

v49 live integrated result **partial**, not a released co-op: two ordinary-input nonfixture native Linux GL peers, 147/147 matching original controller transactions with moving P1/P2 independently, three naturally acquired original crystals 962/961/960 (stocks and shared tally1→3), original jump49, crouch16, roll50, shared pause/unpause, 128/128 canonical digests and both native processes exit0. P2's Square input reached the original controller during state47 and did not produce attack state12; no bonus use, checkpoint, death, boss, WAN or Windows qualification in this run. 145/148 independent views passed, 143 actual native HUD frames; three view failures followed roll collision. The original controller collision transition at4958 snapped P2 by (-4699,-378) into P1's historical coordinate neighborhood, so strict gate false and driver exit1. Receipt `coop/evidence/v49-integrated.json`. This is a genuine integration defect: the original common native collision routine consumes the singleton frame's previous root XYZ at 0x800a0c78/0x800b3aa4.

v49b fixes this at the original frame-context level: bank the native pre-collision XYZ, post-collision XYZ and prior fallback XYZ plus native cooldown fields; run the original timer and historical-coordinate snapshot instruction spans in their original order, restoring common CPU/RAM. Retain the original native root-local Y separately from world presentation Y. Do not invent a roll-specific correction. New qualification gate rejects unexplained large native displacement. Build SHA256 d1a2e936044199d34e560fa4bf09e42f6ed7c75763ac01ce73228b5f046aa6b5; continuous two-peer rerun launched. No claim of fixed runtime until rerun completes.

Original collider/history source mapping generalized across all eleven levels: actual root-load → XYZ-store dataflow on both sides of each original main-frame collision call; corroboration by the original terrain solver's direct X/Z reads. All11 have one unique before-collision XYZ address and one unique after-collision XYZ address (some compiler variants write the former from multiple source branches). Actual fallback XYZ values each read 7–10 times by native terrain solver; native after-collision X/Z read once each. One unrelated Level09 store was correctly excluded by absence of corresponding native reads. Manifest evidence updated; runtime wiring still Level01 only.

Extended semantic source mapping uses the actual terrain-prologue caller result and saved vertical-base stores, original paired 255 HP stores, and connected original stock-grant candidates. The earlier 35-field bank is now fully identified/corroborated for levels1,2,6, with 1–3 remaining unlocated fields per other level. The layout-only candidates remain unqualified, not active runtime addresses. All eleven native snapshot address pairs are cross-corroborated by their native collider.

Original prior-history copy also located automatically in every one of the eleven native frame programs: actual previous pre-collision XYZ loads and contiguous fallback XYZ stores; each overlay has one unambiguous full trio of private snapshot addresses. Manifest verifies all11 with 62/62 tests. 

v49b continuous original-input integrated route **PASS** for this focused but nonfixture two-player Level01 session: 147/147 matching original controller/terrain transactions with moving P1/P2 independently; the formerly bad state50→47 collision recovery at4961 now moved only +41/0 from the second player's own position, no teleport, native continuity true, max native step displacement recorded. Three natural original pickup grants, all 148/148 independent P2 views restored the canonical state (146 native HUD draw confirmations, two HUD-only rejects), shared pause/unpause, 128/128 canonical digests, clean peer and driver exit0. Receipt `coop/evidence/v49b-integrated.json`. This is not a full playable online co-op release: attack input during original collision-recovery state47 did not produce actual strike; original world effect/bonus/health, native moving-platform support, all level/boss integration, ready/exit, save and WAN/Windows qualification remain. Continue from the continuous original integrated profile and source-derived descriptors, not isolated fixture-only implementation.

v50 collaboration split: PR #2's integrated native evidence/link harness is adopted and adapted to the current native compatibility ID; no parallel transport implementation. PR #3 remains experimental in the helper's separate snapshot branch; the assistant there owns snapshot/rollback development, this branch focuses native gameplay. Current v50 replaces legacy P2 damage/healing arithmetic with original bounded, SHA256-checked native instruction spans for actual enemy reaction/debit, polygon traps, swept traps, energy-station contact and original stock/HP cap, plus original fatal trap state33/flag1/root-center writes. The native death flag routes into the existing native life-debit/checkpoint restoration path; no fabricated HP0 for that trap. Original single world pass and guarded contact selection retained. Original audio/world presentation side effects are not replayed for P2; damage contact and fatal respawn in live gameplay remain to qualify. Build SHA256 955196122f0d860779766ce946aa49a08a9311ff9913bfaa34efaf49868cb0d1.

One actual-runtime batch against the owned original Level01 code and exact pinned PSXRecomp linked interpreter passed all effect scopes (synthetic personal HP/stock/position inputs, original effect code and actual station/fatal data, not a played level). Native enemy 255→231 state58/frame0, original shared enemy low byte1d/high byte unchanged; polygon and sweep 231→215→199 state57; underflow 10→0; station 240→248→255 with stock3→2→1, healthy/cadence/outside-radius rejection, native HUD50; fatal original state33, death flag1, actual center, HP255, P1 unchanged. Receipt `coop/evidence/v50-effects-batch.json`. The source-derived `coop/evidence/v50-native-effect-contract.json` confirms original HP and linked native station-stock fields for all eleven levels, differing original damage deltas and exact candidate effect span identities. Non-Level01 runtime activation remains unresolved. Python regression suite and expanded real-input dual-peer route in progress; no full co-op claim.

v50 extended nonfixture route ran 325/325 matching original actor/collision transactions, real original attack state12 (not input-only), three natural pickups, independent movement/pause, 326/326 rendered second-seat views with actual runtime completion counters, 144/144 canonical samples, peers and driver exit0. It reached a real native terrain hazard: original collider changed P2 HP255→239 and entered state39 at5453; no live new effect-scope hook was touched. The original controller explicitly caps state39 at its terminal frame because the original *main-frame* life debit consumes a separate flag GP+280=1. The old route gate passed but the new stronger gate correctly fails unrecovered state39. Receipt `coop/evidence/v50-integrated.json`. This is a genuine missing common death transition, not a particular movement algorithm.

v50c refactors the existing original constructor into one descriptor-based factory (original actual caller, GP/root/body table, exact entry/call/template SHA). One linked pinned-runtime batch executed all eleven main-level original constructors against privately supplied original EXE/PFT, game-start RAM dispatch restored by the existing framework API; 11/11 produced 15 native body nodes, 1424 bytes, no charged cycles and unchanged original P1 root. Receipt `coop/evidence/v50c-actor-factory.json`, generated factory contract and one common adapter. Integrated build linked SHA256 1f27da752a67791d5320ff49cce7fe88ea9d8e7da164aa6568fcfefe54c96da6. The original Level01 live constructor now calls the common factory; non-Level01 actual gameplay remains disabled.

v50d captures any actual original actor/collision death flag1 and independent native lock into the private context; both the actual fatal-trap flag and terrain hazard flag feed the same original native life-debit/XYZ/HP/state-restore spans, also allowing checkpoint recovery from an out-of-region dead position. No invented health-debit condition; signed native underflow is normalized at the personal HP boundary. Strict route evidence rejects an unrecovered native terminal death state. Integrated build SHA256 d304c3eabd0a8f0a0c882da2c64e50d2bf9718df844c6075101bba3c616bd3d2, same real-input route launched, result pending.

v51 adopts current upstream instruction-hook guidance (do not re-enter guest execution from a live branch/load-delay edge; see PSXRecomp [MOD_PACKAGES.md](https://github.com/RetroPortingToolKit/psxrecomp/blob/master/docs/MOD_PACKAGES.md)). Existing original contact hooks only queue the selected native effect in the actor's canonical guest arena; the existing safe original actor function-entry drains those events in order, applying actual original effect spans and original hurt-state eligibility. Duplicate same-slot contacts are collapsed, shared enemy state remains native, and a pending native fatal flag owns the same original independent life-debit/restore. This queue is ordinary canonical mod-memory, not another transport or new game mechanic. Actual linked runtime batch confirmed no HP/world state mutation until safe drain, enemy then polygon original HP255→231→215, subsequent original swept hurt guard prevents duplicate, original fatal flag/center; P1 restored. `coop/evidence/v51-effects-batch.json`. Normal v51 native binary linked SHA256 5a34d4a6008dd23bf1498026c27b415e1e413c77dbc187ed8e12706a86880a89; no uninterrupted v51 live route yet.

Integrated helper PR #3 latest schema3 from commit ad22b7d244433afe8818b19e388a70ffe9614835, preserving current v51 effect and factory changes: reserve existing session-owned actor/GPU arenas through original framework activation, native snapshot provider, local-view host-state checkpoint and exact profile evidence. Re-ran actual pinned framework registry + memory-section unit tests, synthetic cold writer/reader PASS; Python85/85. Separate full linked opt-in `btj-native-coop-integrated-v51-snapshot-probe-v3` SHA256 b31a85727459fd575a1c278c6b52ef7f8854c46acc9ab50781c19f80847aa4ec; save/rollback capability flags remain off. No actual saved-game or internet qualification yet. `coop/evidence/v51-snapshot-unit.json`. The user wants one original world and two independent actor contexts; do not recreate or duplicate world simulation, prioritize integrated campaign gameplay and no secondary enhancements.

Actual v50d live result: 325 native controller/collision steps and 144/144 canonical samples matched. Real terrain collider emitted flag1 at tick5453, HP239/state39; same original life-debit and respawn spans restored P2 to the shared initial checkpoint at5456, HP255, lives5→4, P1 HP255/lives5 unchanged, exact native restoration in both peers. Three local views discarded at5459/5462/5465 after respawn; two earlier HUD-only rejects at5099/5102. Runtime reports 323/326 successful views, zero verification mismatches; both peers exited cleanly but stricter route gate correctly failed. Evidence `coop/evidence/v50d-integrated.json`. Camera/HUD and full integrated route remain unqualified; no claim of release readiness.

v52 migrates the original native frame entry, surface attribute invocation, collision wrapper, input fields, coordinate-history bindings and native life-debit routine into a generated common runtime descriptor. Addresses and exact identity windows come from the owned original EXEs and prior source manifest, using no copied original instruction bytes. All 11 main-level descriptors verify the original functions in the linked pinned PSXRecomp runtime. A single batch also executed the exact original native life-debit span per overlay after the original actor constructor: 11/11 changed projected lives 7→6, restored P1 lives5, and confirmed the three history bindings; Level09 genuinely uses a 16-bit lives field rather than the other 8-bit fields. `coop/evidence/v52-native-frame-contract.json`. Current continuous Level01 calls the same descriptor-driven original entry points. Other overlays still need connection of their full personal banks and shared world/render hooks; these results are not 11 playable levels. On original respawn, clear the old personal follow-camera history, then establish a native-data camera target at the restored location, matching fresh placement; whole live route pending.

Added isolated `native-integrated-recovery` build mode and `--recovery-probe` qualification. This uses the pinned runtime's existing host-coordinated save/load (no invented state format, new network protocol, or game data exports); normal v52 still refuses saves/rollback. The probe requires successful safe-boundary save and load generations on both peers, actual player movement away from the captured state, restored native actor step/position/HP, and live lockstep without desync. The new executable linked; actual recovery qualification pending. Sources: [PSXRecomp NETPLAY.md](https://github.com/RetroPortingToolKit/psxrecomp/blob/master/docs/NETPLAY.md), [MegaMan X4 Recomp playtesting](https://github.com/mstan/MegaManX4Recomp/blob/master/docs/PLAYTESTING.md). Python 85/85 tests passed; pinned runtime package and game remain unchanged.

v51 actual snapshot-provider live Level01 run: 148/148 verified P2 views, 128 matched canonical samples, 147 identical native actor transactions in the common interval, snapshot reservation and local-view host guard verified. One peer executed one final native step after the other exited at route shutdown (all common rows exact); original strict driver gate failed. v53 evidence gate allows only one ordered terminal row strictly beyond the common canonical interval, after the completed clean route, with isolated native transaction checked on both peers. Re-evaluated preserved logs pass under that bounded rule; original failure retained in `coop/evidence/v51-snapshot-live.json`. Two HUD-only suppressions occurred; actual saves and WAN still unqualified.

v53 uses the same canonical 50-slot personal context bank on every original main-level overlay. The original source fixes field widths; Level09 has halfword lives and no adjacent byte, Level04 retains floor and old base in registers, Level11 retains old base in a register. Those absent fields are explicit absent slots, never an address alias. All native collision histories, original actor jump-coordinate triplets, original damage/health/resupply fields and camera counters are bound by source evidence. Integrated Level01 now calls common capture/project functions while preserving exact previous bank ordering. Actual pinned runtime constructor + life debit + bank projection batch passed all eleven; whole original main RAM restored byte-for-byte after projecting and restoring controlled bank values. Evidence `coop/evidence/v53-personal-bank.json`; not a live 11-level campaign result. The original checkpoint camera resets follow interpolation but retains a previous native camera target if a checkpoint has no new type0 trigger. The separate v53 recovery profile is compiled and an extended actual two-peer gameplay + stock save/load probe is running. Stable co-op precedents use the same project pattern: [MegaMan X5 original actor memory projection](https://github.com/mstan/MegaManX5Recomp/blob/master/src/mods/mmx5_coop_memory.c), [native snapshot provider](https://github.com/mstan/MegaManX5Recomp/blob/master/src/mods/mmx5_coop_snapshot.h), [original campaign transition hooks](https://github.com/mstan/MegaManX5Recomp/blob/master/src/mods/mmx5_coop_plugin.c). No X5 game code/resources copied. Main/secondary enhancements unchanged.

v54 moves the original hurt countdown, camera countdown, and before/after-collision XYZ-history instruction spans into the same shared original-frame descriptor. This removes Level01-specific scope PCs in the integrated actor step. L05's original hurt debit is split by unrelated shared engine calls before its clamp/camera segment; both original data spans are executed, without replaying the intervening engine calls. The actual original-code batch passed all eleven overlays: native timer decrement and original previous/current history copies, preserved P1 root, original constructor/life debit and the common context-bank restoration. `coop/evidence/v54-native-frame-spans.json`. This is a shared actor-frame implementation, not separate recreated movement; other-level gameplay, world hooks, final renderer and campaign transition remain unqualified. v53 extended live recovery test is still executing; v54 normal build linked separately. Parser regressions 87/87, including bounded terminal tail and recovery-profile isolation.

v55 binds the original checkpoint XYZ, HP/death and animation reset data spans for every main-level overlay, including delayed Z storage (Level02), independently loaded native 255 HP values (Levels07/08) and different original checkpoint coordinate conventions. The same integrated actor transaction now uses descriptor-selected source spans rather than fixed Level01 reset PCs. Actual linked original-code batch passed all eleven: exact native XYZ, HP/display255, cleared death flag and reset original state/frame, preserved P1 root. Evidence `coop/evidence/v55-native-respawn.json`. Direct additional ground wrapper identified for Levels01/02/05; other overlays' original post-restore terrain processing is still gated, not silently guessed. No claim of live full-campaign support. v55 native executable linked; v53 extended full live stock recovery probe remains in progress.

v53 actual extended nonfixture route with the common original bank and snapshot provider: 325 matching native frame transactions, 326/326 independent local views (the three previous respawn camera discards are gone), 144 matched canonical samples, actual native terrain death at5453 and independent original checkpoint restore at5456, P2 lives5→4, P1 lives5/HP255 unchanged. Original in-session driver stop after save was a test boundary race: host logged a further native step at the save target while the guest was intentionally frozen before it. Both actual framework SAVE files are byte-for-byte identical (1,844,157 bytes, SHA256 9f5ade7aa6a7ef7ba86a1f65b0829088366cb058af7d6857f9984146cc16ffb6); stock comparison tool also found no differing sections. Preserve the original failed receipt, do not claim in-session load. `coop/evidence/v53-recovery-session.json`.

Actual cold recovery proved the stock save path: new matching native processes booted only to netplay tick83/82, then the original host-coordinated LOAD protocol loaded the saved in-game state on both peers. Runtime completion generations report success, native actor step327 with exact saved coordinates/HP and personal lives4, P1 coordinates preserved, then actual P2 controller input moved P2 independently 180 units (step351). Post-load native actor overlap25 exact, 24 separate views, three matched canonical samples (0/32/64) and no desync. `coop/evidence/v53-fresh-native-load.json`. This is a true reusable stock development snapshot for this existing profile, not a bypass, and no copyrighted save bytes are committed. New developer harness `qualify_native_resume.py` can skip the long original startup in matching compatible sessions using the verified framework path. Subsequent integrated v55 source still needs live campaign/world/view qualification, and WAN/rollback/Windows remain unqualified. Standard profile flags remain gated until integration is complete. No automated schedules.

Fresh v55 live qualification also loaded the actual v53 stock save using the upstream compatibility check, without bypasses or repeated campaign startup. The latest source incorporates common bank, timer/history and native checkpoint restore descriptors; v55 experimental native binary SHA256 6415fa81c7e6c6bda846531cf9b32144243b9bc4e7aacd63ebf307d0c02e56b9. Both fresh peers reached netplay tick86/85, stock LOAD restored native step327 with the exact original saved position and four lives, P2 moved independently to step351, 25 matching native rows, 24 independent views and canonical hashes at0/32/64 all matched. Evidence `coop/evidence/v55-fresh-native-load.json`. This verifies a practical fast iteration path across these compatible refactors. It still does not activate the full eleven-level campaign, validate WAN/rollback or release Windows. Python87/87; standard v55 flags deliberately remain disabled pending full qualification.

v56/v57 replaces Level01-only entry routing with original source-derived constructor, actor, collision and personal-field bindings spanning all eleven main overlays. PSXRecomp's existing function-entry hooks are registered for the actual resident original entries; exact per-overlay GP/caller/entry checks reject other overlay code. One shared native actor factory and context projection reuse the original controller; on a newly initialized overlay the native P2 body copies the actual P1 initialized pose, remapping private body and child-list pointers. Personal banks, native timers/histories, life widths, respawn and original camera fields use the source-based descriptors, not duplicated gameplay. Native camera selection and follow functions are invoked in a reversible camera scope for P2; the actual source-derived camera batch passed 11/11 along with constructors, actor dispatch, pose isolation and original checkpoint restore. Both experimental campaign builds linked using the pinned original PSXRecomp stack. The batch is not evidence that all levels play or render: non-Level01 world effects and local rendering are still gated. The normal profile remains restricted, WAN/rollback/Windows remain unqualified. See `coop/evidence/v56-native-stage-dispatch.json`; no original game/save bytes committed.

Real Level02 milestone: v56 entered through the original retail password menu (`METROPOLIS`) in two native LAN peers. Native P2 constructor and initialized pose ran on both; 88 exact original-controller rows up to the save matched, P2 moved 1710 units using original input/ground code, and all eight canonical samples during live Level02 before save matched (191 including boot). At tick7003, stock coordinated save produced identical 1,851,301-byte files (SHA256 af205aeb063835ca70f6407f8e50056b0bffb584e39881e3f7949094bf47afd9). `coop/evidence/v56-live-level02.json`. The private checkpoint is retained separately, not distributed or committed.

v57 changed the network compatibility profile ID to prevent mixing the old and new gameplay implementations. Two fresh v57 peers restored that actual Level02 save at startup via the native protocol, with exact restored P2 coordinates/HP and five lives, and moved P2 again through the native controller. The original follow/target camera also returned valid independent P2 camera state in both processes, 4 matching observed calculations, 25 actor rows and three canonical hash samples thereafter; no independent framebuffer claim beyond Level01. Repeated successfully using only the verified prior receipt and retained save (no old private logs needed). `coop/evidence/v57-level02-native-resume.json`. Experimental and ordinary profiles link, Python 87/87. Next: generic native rendering and original shared object interactions across overlays, then boss/exit/campaign requirements; no cosmetic work. LAN only; no WAN/rollback/Windows release yet.

v58 changes the own-view renderer from hand-dispatched individual object categories to the original native scene render dispatch. `generate_native_render_binding.py` derives actual resident flip, terrain, matrix/fog/light, original region-special/static/platform, pickup, effects, Harry body, HUD and GPU ordering-table routines from all 11 original main overlays, using exact source SHA guards and actual relocated native fields. The new shared experimental adapter uses the existing PSXRecomp `psx_mod_render_local_view` sandbox for both local seats, executes native region functions only inside the disposable rendering transaction, reprojects the actual two original actor poses, and calls the original HUD. The shared canonical world still advances once. Real Level02 stock save loaded in both peers and original input moved P2; 24/24 whole scene/HUD local image commits per peer, same canonical actor hashes across all 24 paired ticks, three canonical digest samples and 25 native actor steps match. Framework verify_mismatch=0, no aborted passes or dropped device writes. The actual composed presented-image ring returned distinct views of both Harry models, original city terrain and HUD; canonical screenshots were byte-identical as expected and not confused with own-view captures. Evidence `coop/evidence/v58-original-region-render.json`. All 11 source bindings were generated; runtime image qualification beyond Level02 is pending. This is not yet a full co-op campaign: canonical shared world update/contact/target hooks, boss arenas, exits and progression remain incomplete outside Level01. Software GL cloud rendering is diagnostic, not final performance. Existing stock local-view precedent [PSXRecomp RENDER_PASSES](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/docs/RENDER_PASSES.md), [NETPLAY](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/docs/NETPLAY.md), [Mega Man X5 Co-op releases](https://github.com/mstan/MegaManX5Recomp/releases); framework used directly, no external title code copied. No proprietary snapshots/assets/screenshots in Git. Python 87/87.

v59 binds the first original shared-region count read in every main overlay, including actual delay-slot count reads. The P2 region is merged once into the existing native list before original world dispatch; the original list is rebuilt by the original frame and no second canonical world loop is introduced. Exact original code/field identities and controlled native RAM list append/dedup/refusal passed 11/11. Actual Level02 two-peer cold restore exercised the installed original hook: four matching P2-region observations found P2 already in the original four-region list, no duplicate. Local render and canonical digest qualification remained successful (24 matched scene commits per seat). Remote addition in an unmodified live session remains unqualified. Evidence `coop/evidence/v59-shared-region-native.json`. The same source generator binds actual root/contact/position/index/Y-origin sites for all 11 pickup dispatchers. These contact sites are metadata only; do not activate them until personal/shared grant routing is integrated.

The original pickup dispatch audit now accepts the source MIPS switch index computed in the branch delay slot instead of incorrectly insisting on a NOP. All eleven original active type dispatch tables now resolve uniquely (86 active type routes). `coop/evidence/v59-original-pickup-routes.json` ties them to original consumed/timer/stock/life/checkpoint PC candidates and exact code hashes. This exposed actual cross-overlay type-number differences: e.g. Level01 stock +1/+5 and life are types 0/3/4, while Level02 stock +1/+5 and life are types 2/9/10; the native checkpoint type changes from 1 to 0. No guessing by appearance or numbers. This is source evidence, not completed P2 pickup effect integration. Python 88/88, including native jump-table delay-slot regression. Both work branches outside `native-coop-integration` unchanged. The private verified Level02 snapshot remains reusable, but no original data bytes or screenshots in Git.

v60 uses the original native pickup dispatcher across the main overlays rather than reconstructing each item. `generate_native_pickup_binding.py` derives real resident region loop/count/type/state/timer arrays from source register/stack arithmetic for regions0/1/35, exact original physical-contact input, original state/visibility branches, original checkpoint coordinate-copy sites and source-identified stock/life/checkpoint routes. The runtime's guarded native instruction hooks now admit distinct exact opcodes at reused overlay PCs (e.g. Level03/06 both use 0x80047c58 with different actual instructions), preserving exact resident checks and one owner per PC/opcode, instead of failing registration. P2's original actor input pointer/state is selected only when genuinely closer and adjacent; original native checks/consumption/awards run once. The existing native P1 field change is checked against the actual consumed slots before mirroring personal stock/lives to both players; native checkpoint writes accept actual selected P2 position/base and update the real shared checkpoint. The ordinary experimental campaign probe has no placement fixture. All eleven pinned-runtime exact source/array/route batches passed (38 identified shared stock/life/checkpoint routes). Level02 live controlled-placement fixture: original item IDs 616, 609, 653 and 416, actual native types 2,10,9,0. Native world bytes 02,02,02,01 on both peers; personal stock 0→1→6, lives 5→6 independently for both; actual checkpoint coordinates -27104/-3840/-6992, timer128 at commit. Four matching canonical digest samples (0/32/64/96), no synthetic stock/item-state writes in the fixture. The unmodified (no-placement) v60 campaign profile restored original Level02 and passed 24/24 whole scene/HUD views on both seats, 25 actor rows and three matching canonical hash samples. The native snapshot readiness guard now additionally refuses mid-pickup transactions, rerun normal profile passed. Evidence `coop/evidence/v60-original-pickups.json`. Broader remaining original item types/individual usable bonuses, enemy and trap effects and full campaign are still not finished. Source reuse precedent [Mega Man X5 coop](https://github.com/mstan/MegaManX5Recomp/blob/master/README.md), stock original native controller/PSXRecomp used directly; no third-party title code copied. Python88/88. No proprietary game data committed.

v61 extends the original shared mechanics dispatcher to the actual energy-column native effect. The source generator identifies eleven real original column types, contact gates and exact native debit/heal spans, retaining the original radius, timer cadence, stock debit, HP increment and cap. The pinned runtime qualified the actual source spans for all eleven main overlays (including low HP, capped HP, full HP and empty stock) with independent native field restoration. Level02 controlled two-peer fixture started from the verified stock save, processed the v60 four original pickups/checkpoint, then placed P2 beside existing column #840 with test-only HP231. Original source code processed three heals at ticks106/118/130: P2 HP231→239→247→255, stock6→5→4→3, P1 HP255 and stock6 unchanged. Both peers agreed on native world bytes, checkpoint and canonical samples through tick160. The unmodified non-placement campaign probe independently loaded the stock save, moved P2, matched 25 native actor rows and rendered 24/24 real local views per seat with zero canonical mutation. Python 88/88. Evidence: `coop/evidence/v61-original-healing.json`. These are source-qualified shared mechanics and one live Level02 fixture, not a complete co-op campaign, Internet test, or released build. Remaining critical work is the original enemy/boss, lever, platform/trap and bonus-dispatch integration across overlays, followed by ordinary actual campaign transitions and presentation.

v62 integrates the common original enemy update dispatch rather than adding enemy-specific artificial AI. `generate_native_enemy_binding.py` proves the original per-region count/position/type layout, original 45-million squared-distance cull, main-loop region gate, and direct native AI call/return paths across the eleven main overlays. The actual original enemy table sources have 331 placed slots and 45 original AI call sites; the pinned-runtime source/selection/restoration batch passed all eleven and all 331 controlled slot choices, including ties. The existing original Level01 combat path remains unchanged; the new adapter runs in the experimental non-Level01 native campaign profile. It extends the existing native region list when necessary, chooses P2 only if nearer and its original transformed collision anchors are available, and invokes the original enemy function once with the selected actor's own original state, native body pointers and collision output. It reuses the actual original body renderer for a deterministic uncharged geometry-only call in the reserved PSXRecomp DMA arena, restores main RAM, scratchpad, private actor fields, CPU/GTE and temporary DMA words, and retains only native collision anchors. The selected original AI may change shared enemy/world state once; P1's original personal fields and collision output are restored, P2's original HP/action/frame and other personal fields are committed. The source architecture follows the same established separation of simulation and local views in [PSXRecomp](https://github.com/RetroPortingToolKit/psxrecomp/blob/master/docs/NETPLAY.md) and [MegaManX4Recomp](https://github.com/mstan/MegaManX4Recomp/blob/master/docs/PLAYTESTING.md); no third-party game assets or AI code copied.

Live Level02 controlled-placement test from the verified original stock co-op state: all four native enemy types 0–3 ran their own original functions in P2 context, 127 matching native visits, native damage 50/25/24/24 (P2 255→205→180→156→132, P1 255 throughout), original hurt states 55/33/58 reached the original controller; 7/7 logged native geometry passes wrote 45 original anchor words, uncharged, no blocked device access, complete restoration. Both clients shared canonical samples through tick192 without desync. The normal campaign build with no placements loaded the stock state and moved P2, matched 25 native actor rows and 24 original views per seat, zero renderer verification mismatches. Python 88/88 and factory batch 11/11. See `coop/evidence/v62-original-enemy-dispatch.json`. This is real original enemy targeting and personal damage/animation, not yet complete kill/score, simultaneous multi-target area attack, P1-dead targeting, boss or full campaign qualification. The next critical native interactions remain passive traps, platforms/lever/bonus routes, boss overlays and actual campaign transitions; no non-co-op enhancements.

v62a independently tested the original pickaxe-to-enemy kill path with real second-player pad input in a separately compiled controlled-placement attack fixture (no injected attack/current enemy health/death or score writes). Actual Level02 type2 encounter #224: original first hit at sim82 set native enemy state5 and contributed +500 score, no kill; actual second hit at sim214 set original death state6 and contributed another +500 and exactly one kill. Both actual peers' resident score/kill/state fields agreed at 1000/1/6, starting 0/0/0; 23 matched native attack action rows, canonical samples through sim192 plus identical original final fields and active non-desynced peers. The original source itself supplies both award values; the adapter never reconstructs them. The normal v62 campaign path is unchanged; fixture-only macros isolate diagnostic placement and reward logging. `coop/evidence/v62a-original-enemy-kill.json`. This qualifies native kill and shared award on the actual Level02 type2 enemy, not every enemy type, complete removal animation, boss overlays or full campaign.

v63 integrates both original native object-region dispatchers (special mechanics and 3D/static objects) rather than creating replacement objects or individual traps. The source generator proves the exact original loop, resident slot tables, 65-million squared-distance cull, retirement edges and seven actual source screen culls across the eleven main overlays. Existing source actor/body/health projection from v62 is reused by both enemies and mechanisms. Remote P2 selects an original object only when P1 is outside that original broad phase; original P1 nearby interaction remains unchanged and original shared world logic runs once. Source energy-column types remain on their established independent original effect route. The selected remote object executes the actual original native body/animation/contact/event code, with P2's original player context, source actor Y convention and original geometry; original screen culling no longer excludes the other player's selected original object. For world-coordinate mechanism contacts, the renderer's signed 16-bit intermediate coordinates are recovered from their congruent values around the actual native actor root, preserving native anchor offsets rather than inventing hitboxes. The pinned source batch passed 22 dispatcher identities and all 6,791 actual placements (1,677 mechanics + 5,114 3D/static objects), including P1-priority/remote-selection checks and original-coordinate-wrap checks at all eleven levels.

Actual Level02 two-peer controlled-placement fixture from the saved original game: 1,163 matching original dispatcher visits covering 23 kind/type pairs. Real P2 Square input changed the actual shared special mechanism #449 type3→7 at sim70. Both peers read the original resident type byte7. Native special mechanism #1033 type5 damaged P2 255→205 at sim91; native type1 #672 damaged 205→189→173 at sim169/175, P1 remained 255. Actual native controller steps retained the independent HP and original hurt-state processing. Seven canonical samples through sim192 matched. Unmodified campaign probe load/movement/render passed 24/24 real local views per seat with zero renderer verification mismatches, and the previous four-type original enemy damage/animation fixture also passed on this integration. Python 88/88 and factory source batch 11/11. Source and receipt: `coop/evidence/v63-original-mechanism-dispatch.json`. This is remote-object original mechanism integration, not universal simultaneous both-near passive contact/lever/bonus/transport qualification, boss integration or complete campaign. Existing source game and PSXRecomp's shared simulation/local view architecture remain in use; [PSXRecomp co-op precedent](https://github.com/mstan/MegaManX4Recomp/blob/master/docs/PLAYTESTING.md). No original assets, snapshots or game executable bytes committed.

v64 extends the same two original mechanism/static-region dispatchers to overlapping P1/P2 interactions, not per-object replacements. All 22 source entry/retirement/broad-phase contracts and 6,791 physical slots across 11 main overlays passed the actual original-source batch. Where both actors are within the original radius, a disposable native region invocation evaluates P2 before the existing canonical P1 invocation. It uses stock contact/body/health code, excludes P2-only remote objects and personal energy columns (already handled separately), and restores native RAM, CPU, scratchpad, temporary GPU, timing and original packet state; only verified personal actor effects are retained. The canonical world still updates once. Actual Level02 two-peer controlled placement at original type1 object #672, tick169: both players began at 255 HP and independently reached 239 HP through actual native original damage, with 7/7 shared canonical samples through tick192, native return witness, no device access or charged guest cycles. Normal no-fixture build cold restored and rendered 24/24 original local views per seat with zero verifier mismatches. 88 Python tests passed. Earlier alternate P1 teleport near type5 hit original arithmetic BREAK; that fixture is not qualified. The disposable pass does not commit P2 shared object mutations when P1 is also in range. This remains experimental, not a complete co-op campaign, and does not qualify every hazard, boss, transition or WAN. Evidence: coop/evidence/v64-original-overlap-contact.json. Reuse pinned PSXRecomp native mod and render passes; no proprietary inputs committed.

v64 remote-only v63 regression also passed with the new source gates enabled: original P2 Square mechanism activation, original type5 and type1 damage, independent P1 health and seven matched shared hashes.

v65 reuses bounded original shared pickaxe action branches instead of replacing their state changes, or replaying an entire object update to commit a second world event. All eleven source main overlays were inspected; three exact bounded original action branches (L02, L08, L09) passed original class/range/merge source guards. The original source itself computes the action range in a read-only pinned-runtime span when both players attack: P1 retains priority if its actual original hit qualifies; otherwise P2 can qualify through the same original range span. The canonical original action branch runs once, with only original P2 state and native pickaxe anchors temporarily projected; P1 state/anchors restored at common merge before the remainder of the original handler. The linked original-source batch passed 11/11, including the three actual range prefixes (near accepted, far rejected). Two real native Level02 LAN peers loaded the original stock state with controlled placement and physical pad input: #449 type3→7 once both when P1 idle (tick79, state0 restored), and when both attacked (tick85, P1 original state12, dual=1, P1 miss/P2 hit); 4/4 canonical samples through tick96 in both runs. The normal no-fixture build cold restored and rendered 24/24 original local views per seat with zero verifier mismatches. 88 Python tests passed. Earlier dual placement gave native P1 state47, not an actual dual attack; corrected fixture used player placement/facing only, then waited for real P1 native attack from pad input. No alternative mechanics, no proprietary inputs committed. Other original source action shapes, complete campaign transitions, bosses and WAN remain unqualified. Evidence: coop/evidence/v65-original-action-arbitration.json. Existing pinned PSXRecomp source span/runtime approach: https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/docs/NETPLAY.md; original per-player co-op precedent https://github.com/mstan/MegaManX4Recomp/blob/master/docs/PLAYTESTING.md.

v66 identifies the actual original end-of-level static object case and original result commit on every main overlay: unique original switch handler, exact source SLT distance comparison, native common rejection edge/prerequisites, exact stage-mode/result writes and one original resident exit placement per level. One shared adapter gates the original source compare using both native actor positions and the original source radius (L02 squared threshold88163; ten others128163). It refuses speculative or remote-P2-only advances; leaves original world, keys, locks, results and scene logic unchanged. Linked original-source batch 11/11 verifies all actual placements/identities and all four proximity combinations. Actual two-peer Level02 source exit #655/type41: nine matched native comparisons rejected the first player alone (ticks4–28), then both native players were admitted at tick40 and the original game's shared result commit ran once, identically in both peers. Three canonical samples through tick64 matched. Normal no-fixture build cold restored and rendered 24/24 original local views per seat, zero verifier mismatches. 88 Python tests passed. No original keys, result flags or transition state fabricated by fixture; controlled native positions only. Initial diagnostic rejected the private external P2 actor arena as non-main-RAM; corrected using existing native actor arena range and requalified. This is native shared exit admission and actual first result commit, not a proof of loading/playing the next level: waiting HUD, two-seat result-menu confirmation, campaign handoff/carry, bosses and WAN remain unfinished. Evidence: coop/evidence/v66-original-shared-exits.json.

v67 binds both actual original results-screen exit paths (the early Cross branch and the final wait-loop Cross branch) and the original source-calculated extra-life addition across all eleven main overlays. Existing native result screen, score calculation, save/title/scene loading stay original. A previously unused canonical actor-arena word latches independent seat confirmations (P1's actual native pressed bit; P2's actual reserved canonical pad edge with release-before-confirmation); neither player alone can advance the original source. Existing snapshot MODMEM retains the readiness word. P2 receives the actual original calculated bonus once against its own native life total, with the original 99 cap. The pinned original linked source batch passed 11/11 identities, both confirmation orders and positive/capped bonus helper checks. Actual Level02 two-peer controlled exit to original results, two native Cross confirmations: original life delta0 at tick73, first seat confirmed at tick227 and waited through251; second at254 released the original result. The original boot/controller loaded Level03 without a scene write or level-skip, executed original factory generation2 previous2 carry1, bootstrapped P2 at tick1595 with 255 HP and 5 lives, then real P2 input moved the original actor while P1 body remained untouched. Both local native views: 12/12 in new stage, shared canonical hashes52 through1632. Stock coordinated save target1637 produced byte-identical private Level03 saves; saved actor step14 at (-35277,-18669,255). Fresh matching normal peers cold-restored that actual save, moved P2 again and rendered 25/25 original local views per seat. Normal Level02 24/24 views; 88 Python tests passed. No original data committed. Actual source bonus was zero (positive live reward remains unqualified). Original visual ready counter and explicit shared return-to-menu choice still pending, as do remaining actual handoffs, bosses and WAN. Evidence: coop/evidence/v67-original-result-handoff.json and coop/evidence/v67-live-level03.json. Reused the pinned PSXRecomp canonical input/snapshot and original stage loader; source references https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/docs/NETPLAY.md and https://github.com/mstan/MegaManX4Recomp/blob/master/docs/COMPLETE_STORY.md.

v68 generalizes the existing original source exit fixture and qualification driver over main overlays 02–11, using each original exit descriptor rather than writing another level-specific route. A canonical test-only pad chord arms placement after stock coordinated LOAD; it cannot change ordinary gameplay builds, and avoids the pre-resume placement seen in the initial generalized fixture. Fresh Level03 loaded from the actual v67 transition save. Both actual peers placed first player at original slot956 at tick68; original exit rejected one player until phase2 tick104, then actual original shared exit committed once. Native results first confirmation tick359, remained waiting through383, second confirmation tick387. The original boot/controller naturally loaded Level04, factory generation3 previous3 carry1, P2 original bootstrap tick1736 at (-21920,-1536,-17280), 255 HP/5 lives; real P2 input moved -206 Z with P1 body untouched. 8/8 original per-seat native views; 56 shared canonical samples through1760. Actual coordinated save target1765 produced byte-identical private Level04 checkpoint; actor step10 at (-21920,-17576,255). Latest normal Level03 cold restore 25/25 original views per seat. 88 Python tests passed. Evidence: coop/evidence/v68-native-level03-handoff.json and coop/evidence/v68-live-level04.json. No natural full traversal or full campaign completion claimed.

v68 also generalizes the existing native actor constructor to accept source-verified allocator base/cursor offsets and actual original template/heap lengths. Each of the three owned original boss overlays has the **same exact original Harry constructor body** as the main campaign; its native allocator's GP fields differ. Derived the actual three Harry callers, templates and allocator identities; the Gladiator's original 1116-byte template allocates 1408 bytes, Kryl and Baku each 1132/1424. Pinned actual original constructor batch 3/3: all three produced 15 native player nodes in the reserved private arena with zero charged cycles and unchanged P1 root. Main original constructor regression 11/11. Source controller candidate inventory records actual direct call/argument functions and GP accesses, not an ownership map; these boss factories are not enabled in the gameplay profile yet. Boss-specific original input/collision/combat/render/transition scopes still require integration; Gladiator's different heap size also requires snapshot shape adjustment before enabling. Evidence: coop/evidence/v68-original-boss-factories.json. Source only and private native qualification, no proprietary code/assets or private links committed.

Fresh matching normal v68 peers also cold-restored the actual Level04 checkpoint: expected/restored actor coordinates and HP matched, actual P2 input moved the original actor, 24/24 original local views per seat and three shared canonical samples. This is a verified reusable development starting point immediately before the first boss route, not a released playable campaign.

v69 original boss integration checkpoint: actual controlled native Level04 exit,
stock results (both real confirmation edges) and original loader transitioned
both matching peers to the real Gladiator arena, using the same original Harry
factory with its native 1408-byte private heap and carried personal resources.
Observed actual native boss input/actor-motion call pairs in all three source
overlays (existing PSXRecomp hook / actor projection architecture, not invented
mechanics). Distinct diagnostic profiles only. First attempt in genuine native
intro state8 yielded 35/35 restored original controller+motion scopes, zero
horizontal movement; no false pass. Waiting for the actual original player's
controllable state9, then real P2 input, gave 35/35 valid native transactions,
32 movement rows, P2 Z2048→6318 while P1 X3072/Z2047–2048, zero P1 body writes,
blocked accesses or charged calls; 71 matching native controller entry/return
pairs, 45 shared digest samples through tick1408. The actual original boss
scene was retained using the pinned runtime coordinated save at tick1309;
both saves byte-identical (private only). Fresh matching v69c peers loaded that
checkpoint through the existing stock provider and performed 34/34 native
motion transactions, 28 direction-driven movement rows and six matching
canonical samples. Normal Level04 no-fixture cold regression: native motion,
24/24 genuine local views per seat, zero renderer verifier mismatches. Original
source factory batches: 11/11 main levels, 3/3 bosses; 91 Python tests.
Source-only original password route proof verifies actual native US shell
three boss selection IDs14/15/16, so future QA can avoid unnecessary repeated
campaign traversals. Evidence: coop/evidence/v69-original-gladiator-handoff.json,
v69-original-gladiator-motion-initial.json, v69-original-gladiator-motion.json,
v69-live-gladiator.json, v69-cold-gladiator-motion.json,
v69-normal-level04-regression.json and v69-source-boss-passwords.json.
The native boss motion qualification is not yet a playable shared battle;
source contact/intro completion, boss target/damage/defeat, independent native
boss cameras/HUD, Kryl/Baku runtime and remaining campaign/WAN remain to
integrate. No secondary features or original game data committed. Primary
sources: https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/docs/MOD_PACKAGES.md
(noncommercial pin unchanged) and https://github.com/mstan/MegaManX4Recomp/blob/4cd9fd9ff0da6b927e51ac374dc4525434398441/src/mods/mmx4_coop_plugin.c (MIT architecture precedent, no third-party title code copied).

v70 original Gladiator shared combat/objective: connected native closest-target
selection at the original distance/heading instructions (one canonical boss
AI execution; native angle and secondary aim functions unchanged), original
per-player source collision/contact and native HP debit using the prior
original actor projection. In actual independent directions-only two-peer
test, P2 HP64→62→60→58 while original P1 HP stayed64; 82/82 original
contact scopes, 81/81 source native distance outputs, both target seats,
10 matched canonical digest samples. The actual original four-crank objective
was then qualified in one matching two-peer session with controlled original
type4 placements at slots6,1,5,7 and actual P2 Square input.
Four original contact/phase helper transitions 1→2→3→4→5 at ticks
102/264/440/599, shared count4/phase5 on both clients, P1 original actor body,
HP and coordinates preserved during each commit. Source shared native phase
routine runs canonically once only after the actual source P2 contact preview
witnesses the corresponding phase advancement. No new mechanics or synthetic
phase writes. Ordinary main Level04 cold-load/movement regression passed
24/24 actual per-seat views, zero verifier mismatches. All-crank run:
190/190 actual native distance outputs, both targets, 54 secondary aim
observations, 191 native motion rows, 21 matched canonical samples through
640; 93 Python tests. The complete native objective is demonstrated under
controlled source placement, not full natural traversal/boss completion.
Boss independent local view, fatal/respawn, shared finish/results/next
original scene and Kryl/Baku runtime remain pending. No proprietary game
data or private checkpoints in Git. Evidence: coop/evidence/v70-original-
boss-target.json, v70-original-boss-contact-initial.json,
v70-original-four-valves.json, v70-normal-level04-regression.json.

v70 follow-ups: final directions-only boss build repeated three actual P2
damage debits 64→62→60→58, P1 remained64, 83/83 source contact/distance
outputs. Input tracing removed as simulation dependency; with trace disabled
actual stock two-peer load and real P2 input produced identical private
actor X3072/Z2413 step35 and six matched canonical samples.
Repeated all-four source objective produced authentic coordinated stock
checkpoint at t632, both bytes identical, actual phase5/count4. Neutral
continuation to t1390 remained original boss phase5, no final defeat claim.
Original phase-five moving reference 3D native proximity is a personal hit
(state14/15 ends in native health debit), not the victory gate. Exact source
3D arithmetic now selects actual native P2 animated anchor when closer;
original shared boss attack advances once, original P1 state/frame restored.
Actual cold stock phase5 checkpoint, controlled native reference placement:
t90 source squared distance859 (threshold499999), original P2 state14,
P1 actual state9/frame8 retained. Native P2 controller animation continued
and source HP62→58 at t217 with P1 still62, 91 paired native motion rows,
nine matched canonical samples. Evidence: v70-original-boss-contact.json,
v70-boss-untraced.json, v70-live-gladiator-four-valves.json,
v70-phase5-original-personal-hit.json. Actual source boss defeat, independent
views, personal death/respawn and final scene transition not yet qualified.

## Online co-op boss lifecycle and result flow (user clarification, 2027-01-02)

- Boss attempts are shared but do not grant mid-fight respawns. A defeated seat
  waits for the surviving seat; reaching a crank or phase change never revives
  it. If the surviving seat wins, both enter the original results flow. Only
  when both seats are defeated may the original arena restart/continue path
  run. Keep source damage, animations, attack selection and retry resources;
  distinguish an actual native death from HP merely reaching zero.
- For successful main levels and bosses, provide two independent votes:
  Continue (next original stage) and Main Menu (return to original shell).
  Show 1/2 then 2/2 on the corresponding option in original visual style.
  Opposite votes do not launch anything. Use the original game font/assets and
  original transition paths, not a new game/menu implementation.
- Both online and offline single-player saves must use separate slots/namespaces.
  Successful completion should automatically persist the shared co-op progress
  at results, independent of the vote chosen. The old password is not required
  for the ordinary save/load flow. The online menu will expose co-op New/Load
  and ready admission, while offline saves are not overwritten.
- Implementation priority: online co-op first. The current Gladiator chain
  test is the two-alive-seat path; defeated-seat waiting, survivor victory,
  both-dead native retry, co-op result UI and automatic progress save still
  require integration and runtime proof. Do not claim these from the chain
  and confirmation checks alone.
- Keep ordinary New Game/Load Game outside Online Co-op as the unchanged solo
  flow. Online Co-op has New/Continue/Load/Join and a lobby/friend list with
  chosen display name, online/offline presence and invitations. Reuse pinned
  PSXRecomp/recomp-ui lobby discovery, identity, ready, ICE/TURN and LAN work;
  its stable authenticated account id and online-player records are already
  available (not a label). Do not advertise guest-name identity as durable.
- Allow an online host to start alone and a friend to join/leave during an
  ordinary stage or boss attempt. Preserve the authoritative shared world and
  existing personal state on reconnect. First admission during a boss is
  allowed, but a seat defeated earlier in that same attempt stays defeated
  after rejoin. The pinned runtime's existing fixed launch slot map and
  coordinated snapshot barrier are reusable; its documented waiting-room
  join is not proof of mid-session admission. Qualify dynamic membership and
  snapshot transfer separately before claiming drop-in/drop-out.

v71 reuses the actual original Gladiator chain contact and state-16 victory
animation. The native source squared-radius check at 0x8002203c rejects P1
until the independently projected original P2 contact has entered state16;
both reach the original chain and source state16 commits once. A ready P2
does not rerun shared result/scene logic. The original boss result gate
reuses the existing campaign two-seat Cross intent and retains the actual
source menu branch. Cold stock phase-five checkpoint tests: P1 first
native gate mask1 rejected at t70, both admitted t76; reversed order P2
first mask2 rejected at t67, both admitted t76. Original result opened
after stock victory animation, P1 confirmed at t422 and waited until P2
t449; second run t421/449. Both LAN peers match all captured canonical
digests, including after the actual 24-bit FMV digest quiet interval.
The final fixture retains a coordinated, byte-identical actual results
checkpoint at t422 before any vote (private, not distributed). The source
automatic FMV skip is offline-only in pinned PSXRecomp; physical Start
presses did not prove a skip, no source movie is replaced. Initial handoff
runs timed out at the native launcher CD-loading phase (both still active,
no desync), not a crash or proof of missing native transition. Current
long-timeout driver observes actual MDEC, XA and netplay progress.
Native factory regression 11/11 main levels, 3/3 bosses; 94 Python tests.
Source-only new boss fatal contract 3/3: Gladiator and Kryll original
nonnegative HP survives, Baku original positive HP survives; verified
original fatal animation, retry and life-debit sites rather than assuming
identical mechanics. Evidence: coop/evidence/v71-original-gladiator-victory.json,
v71-live-gladiator-results.json, v71-source-boss-death-paths.json. Source
references: original retail US disc supplied locally; pinned PSXRecomp
2bd04c41b43ff561c164bbf2810fd2eb58c5f570,
https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/docs/NETPLAY.md;
original documented chain exit (not code):
https://gamefaqs.gamespot.com/ps/198296-pitfall-3d-beyond-the-jungle/faqs/53345.
The no-placement boss profile cold-loaded that exact victory screen and
actual P1 Cross t66 was rejected until P2 Cross t95; source continued only
after both, 4/4 matching canonical digest samples through tick96. Long
movie qualification: the original stock MDEC/XA movie completed normally,
244 decodes on both peers, source XA off, no desync. Real original launcher
then loaded Level05/Craters: both native factory logs give level5,
previous12, generation5, carry1, root9f000080, 15 nodes/1424 bytes,
zero charged constructor. The original next-stage actor therefore exists
and its existing life/stock persistence was admitted. The following
Level05 player-control bootstrap/render gate was not observed in the
current qualification window; do not claim independent movement or
camera on Craters from constructor alone. Added precise source bootstrap
rejection diagnostics and a stock post-constructor checkpoint path for
future runs. The private victory-result snapshot is retained and can be
restored rather than repeating the entire boss.
In the final extended original transition run, 92 captured canonical digest
samples matched through tick3872. Native Level05 bootstrap was not observed
before its 180-second gameplay qualification deadline. The final source
rebuild with diagnostic-only bootstrap reporting linked successfully.


## 2027-01-02 v72: native rollback qualification and Craters transition

Online campaign remains priority one; original input, actor, scene, contact,
and result functions are the implementation, not separate recreated mechanics.
LAN and split-screen are later: reuse the same shared simulation and network
transport, with two local views (left/right default; top/bottom optional).

### Player-visible rules
- Boss death: no respawn or valve checkpoints; surviving player may win, both
  dead restart the original fight. Drop-in is allowed, but disconnect/rejoin
  cannot revive a defeated seat or bypass the fight.
- Results: two explicit matching votes, Continue or Main Menu, with 1/2 and
  2/2 feedback using original-style assets. Preserve solo flow.
- Separate solo and online saves; preserve existing manual save mechanism,
  autosave at original checkpoints and result completion. The native stock
  snapshots are internal rollback/recovery/testing tools, not arbitrary
  player quicksave/quickload; no mid-boss save abuse.
- Keep gameplay P2P without a dedicated server. Continue the pinned
  PSXRecomp/recomp-net and retcomm-rbengine implementations; use GGPO and
  GGRS as references for verified gaps, not replacement dependencies.
  Reference: https://github.com/pond3r/ggpo/blob/master/doc/DeveloperGuide.md
  and https://github.com/gschup/ggrs/blob/main/docs/setup.md .

### Actual native two-process observations (2027-01-02)
- With the original Level04 stock checkpoint, the isolated rollback QA profile
  first entered stock rollback mode but failed repeated native snapshot saves
  because the original pickup begin/end can straddle a runtime snapshot
  boundary. The source award baseline/ledger guard now admits only a verified
  no-selected-item, no-checkpoint, no-new-grant boundary; it rejects a partial
  source award. Normal delay profile remains unchanged and is not promoted.
- The actual corrected build restored Level04 and moved P2 using original
  actor input, 25/25 original local view frames, confirmed digest samples
  0/32/64; 75 snapshot writes per seat, no post-load write failures. Pinned
  recomp-net impairment was 100 ms one-way, 25 ms jitter and 5% datagram
  loss per direction (approximately 200 ms RTT).
- Actual stronger link test: 300 ms one-way, 200 ms jitter, 10% loss, 24
  alternating native input changes. 170 snapshot writes each; 47 matching
  native actor samples; confirmed canonical digest ticks 0/32/64/96/128.
  Both peers reported zero desync. No misprediction or post-LOAD restore
  was observed; therefore actual rollback resimulation is NOT qualified,
  nor is WAN play. Do not equate entering rollback mode with rollback
  recovery qualification. See compact evidence receipt.
- An authentic Gladiator results stock load followed the entire original FMV
  and Level05 constructor. Both saved the same 1,750,045-byte original
  post-constructor state at coordinated tick 2123. Exact SHA-256 is in the
  receipt; the private development checkpoint is retained separately.
  Original Craters shows PASSWORD/CONTINUE (mode -30, step 0), confirmed
  by original screen and disassembly: source controller checks Cross at
  0x8002e678, mode -30 at 0x8002e680. This is not a new game mechanic.
  Cold-resume driver successfully loaded that stock checkpoint on both seats,
  but the cloud builder stopped before the original gameplay qualification
  finished. Next: continue through the observed source menu with actual
  Cross, then check original P2 movement and two original-camera outputs.
- Cloud workspace was lost after these tests, so the narrow source changes
  were reconstructed from the tested code/observations and preserved here.
  The reconstructed checkout requires a fresh native rebuild and rerun before
  it can be called qualified. The retained original checkpoint avoids
  repeating the boss or movie. The campaign is not yet a playable release.

## 2027-01-02 v73: original Craters play + unified online native build

Recovered the actual owned disc and BIOS from the user's existing split
input, verified both pinned SHA-256 identities, rebuilt v72 with the original
PSXRecomp generator, no recreation. The actual cold Craters constructor
checkpoint reproduced the blocker: legacy PASSWORD/CONTINUE launched the
original card-status workflow and left gameplay mode/step 0, not ready.

The original no-card continuation after Cross is present in all eleven
main overlays. The read-only audit validates exact source controller branch,
Cross gate, mode, enable, step and native button-clear stores. The single
new adapter admits only the new co-op stage's legacy password continuation
with the actual original Cross edge, expected native mode and original
register values; it changes one branch comparison register, not gameplay
RAM. The original controller sets its normal mode, active flag, frame step,
and clears its pads. No manual/in-level save is modified. Native solo remains
without this netplay hook.

**Actual native Craters passed:** stock saved after authentic Gladiator
victory/constructor loaded on both fresh peers, original branch at
0x8002e650 selected tick 272, original P2 bootstrap tick 275 at
(-5385,0,-4598), 255 HP and 5 lives. Real P2 direction input reached
(-3749,-4714), step 21, P1 body unmodified. 20 successful original render
frames for each independent seat, 21 matched actor rows, and 11 matching
canonical digests (ticks 0 through 320). See v73-craters-native-play.json.
This qualifies actual Craters gameplay at the original start, not the
whole level or campaign.

**Faster breadth-first qualification:** read-only source audit verified the
original shell password table and stock loader for all 14 playable scene
IDs (11 normal, 3 bosses). Separate scene-route QA profile uses source
identity and the actual New Game invocation to select a native scene ID,
then all original world initialization and original pad/renderer tests.
It never seeds actor or object state or enters a shipping profile. Direct
scene qualification driver is added; live scene route validation remains
pending. Do not equate static scene mapping with gameplay.

**Unified online profile:** merged the companion v71 ICE/WSS/TURN and
room epoch/rematch work from the user's second co-op chat without replacing
v72 rollback or original source changes. The single non-placement
native-campaign-probe build now includes the existing boss adapters and the
main campaign, excludes all source-route/exit/crank placement fixtures,
uses v73-campaign-probe-netepoch2 identity, and links actual pinned
recomp-net with ICE + WSS available. Verified original-title Linux build
and local capability report. The optional signaling/relay is not a
dedicated gameplay server; direct P2P remains the goal. The companion
six-match test uses synthetic state and local signaling fixtures, not
retail game or WAN. The actual game still requires direct Internet,
drop-in/out, both remaining boss gameplay, camera and complete campaign
qualification. Boss death policy and modern user-visible save/result
menus are not declared complete.

98 original/contract unit tests and 12 imported companion tests passed.
Source audits generated all 11 continuation branch identities and 14 native
scene routes from the authorized original disc. Shell syntax and git
diff check passed. All proprietary disc/BIOS/derived game data remain
private; only source contracts, code and documented evidence are committed.

### v73 follow-up: verified native combined build and direct stage launch

- The actual **unified ICE/WSS-capable native title**, running its stock LAN
  path, repeated the Craters controller/independent renderer qualification
  without placement or direct-scene fixture. Captured 20 original render
  passes per seat, 21 matched actor rows, canonical samples through tick
  320, and original P2 movement. A coordinated stock save at tick 343
  yielded byte-identical 1,892,883-byte playable states; actual P2 step 22
  and position (-3659,-4714), HP255. Private file retained separately,
  verified SHA in v73-craters-native-playable-save.json.
- Direct smoke selection is now live-proven: on both fresh peers the actual
  original shell New Game invocation at 0x8002df60 selected native scene 8
  (Level06), no other level played. Original P2 factory constructed 15
  source nodes, native gameplay bootstrap tick 4263, real P2 direction
  through the native controller moved from (-35180,-4596) to
  (-34847,-4247), health255, 21 identical committed actor rows, 10 valid
  original local view frames per seat and no desync through tick 4320.
  This confirms the direct-loader qualification approach, not full campaign.
- Locally requalified the merged companion ICE/WSS code with the actual
  freshly compiled pinned libraries. Two initial harness runs exposed a
  race: host began a STATE transfer at published tick 80 while its guest
  was stalled at 79, before its test loop could enter the STATE handler.
  This is the harness missing the original coordinated SAVE barrier, not
  proof of a retail-game desync. Reuse PSXRecomp's existing zero-size SAVE
  probe carrying the shared tick; wait for guest ACK before beginning
  the ordinary STATE transfer. No arbitrary sleeps or increased timeouts.
  After this, Direct ICE, forced TURN, and fallback with direct UDP blocked
  each completed two matches in the same WSS room. Both peers reached
  80 and 160 with matching digest b828dbff and exact 262,144-byte
  synthetic state. This is native network-library qualification using
  loopback fixtures, not a production server or real WAN play.
- Added optional authentic stock pre-scene menu snapshot/constructor
  retention to the direct scene driver, and continuous real P2 action
  route after cold native restore. The next stages should reuse retained
  checkpoints and source route rather than replay the full campaign.
- Cold restored the actual playable Craters save in the unified no-placement
  binary. Original P2 movement, jump (state 14), crouch (16/50), roll
  (9/52), and pickaxe (32) all committed in one continuous native control
  route. 87 identical native actor samples, 86 valid renderer frames per
  seat, canonical digests through tick 256, first-person body untouched
  by P2 projection. Both peers restored the authenticated stage state.
- Direct original Kryll (boss 13) launch also succeeded at source shell
  scene 15 (constructor 15 nodes, original controller 0x8001da5c at
  tick 3658; 87 matching canonical samples). This proves original boss
  entry and identifies the actual controller, not co-op combat: the
  generalized actor bank, death, target and rendering adapters remain
  pending for this boss.
- Direct original Level08 also passed native bootstrap, P2 movement
  including original falling state 49 and actual terrain, with both
  independent original render outputs and equal sampled canonical
  hashes. Started at (-38359,-10787), reached (-38272,-10272), HP255;
  21 shared actor rows. See v73-source-direct-level08.json.

### v73.2: retain actual original menu state and eliminate repeated boot

Both native peers issued an actual original stock save while in the
pre-scene menu at source tick 2687, before the next scene was selected.
The 1,871,973-byte hashes matched, and the private original menu state is
retained separately (v73-original-menu-checkpoint.json). Fresh independent
peers then successfully loaded that authentic menu, pressed ordinary Cross,
and reached the same original shell scene selection at tick 85 instead of
the former fresh-boot tick 2770. The direct scene route driver has a
cold-menu path with repeated bounded original Cross edges while waiting;
the verified saved source state is reused, not artificially restored
coordinates. The original source loader still loads each real scene.
See v73-cold-source-menu-routes.json for observed routes; do not call a
scene playable based only on native loader invocation.

The same cold constructor recovery driver now derives the original GP,
mode, frame step and input field from the existing per-level actor/stage
contracts rather than hardcoding Craters. It can reuse any authenticated
main-level constructor checkpoint, and a boss source constructor
checkpoint for the original boss controller observation. Actual further
gameplay is still required.

The original menu cold-load source dispatch reached levels 9, 10, 11 and
boss 14 at the same tick 85 in both peers. Running five original two-peer
sessions concurrently exceeded the cloud builder's sustained capacity;
the runtime starvation watchdog aborted peers after 4–5 seconds without
heartbeat (not a qualified gameplay result). The one-shot remaining
matrix now defaults to a single pair at a time when passed --levels,
reusing the same actual pre-scene snapshot; no scheduled/automatic jobs.
- Level09 then reached the real original 15-node constructor from the
  cold original menu, with matching coordinated stock saved bytes at tick
  1171 (SHA in v73-level09-constructor.json). Private constructor snapshot
  retained for immediate next run. Do not claim movement/render until
  source controller bootstrap and actual input finish.

### v74 — shared original boss motion in the native online campaign

The existing native boss controller/motion adapter now binds all three actual
source overlays. No movement or floor physics was rewritten. Kryll needs its
original post-motion contact entry (0x8002c31c, guarded original call site): a
controller-only probe could advance its falling state indefinitely. The shared
adapter now invokes the native contact in the private actor scope and preserves
its source landing state/actor fields. Its two-peer cold original-constructor
run produced 43 valid rows, 18 horizontal input-dependent world movements, and
native Y bounded from -1314 to -326; P1's original body/world position was
restored and canonical samples matched. The corrected original coordinated
snapshot is v74-kryll-motion-save.json (old pre-contact motion state superseded).
Bakuu's actual original menu route created the stock 15-node actor at tick 928
and its original controller/motion produced 42 valid rows, 33 horizontal input
world movements and 48 matched canonical samples, then identical stock saves at
tick 1522. Both source constructor and motion snapshots retained privately.
Kryll also completed a second cold-load movement run in the unified campaign
profile with ordinary input: 43 valid rows, seven horizontal world movements,
matched canonical samples, Y in -394..-326. The unified development profile
now includes all three source boss movement bindings (new compatibility ID).
This qualifies isolated P2 original movement, not shared combat, individual
boss death/retry, independent boss views, or a full campaign.

Level09's original constructor and P2 ready state are retained. Longer matched
cold-ready experiments refined the prior renderer suspicion: OpenGL and stock
software both stop at tick 79 when P2 moves, with no network mismatch. Removing
only the disposable local effect replay did not fix the longer run. The two
short 60-tick results are insufficient. Moving P1 instead with P2 neutral
advanced to tick 150 with stock OpenGL and matching digests. The stock debug
IRQ telemetry shows one VBlank interrupt entered but not exited (deliveries
138, exits 137); guest cycles and device timers continue while the original
interrupt callback loop remains active and network sim tick is fixed. Local
and projected audio suppression attempts were not a solution and are not
included in the unified build. The original effect renderer stays intact.
Use the retained authentic Level09 ready state, existing runtime IRQ telemetry
and source actor/world contact boundaries to locate the real projection fault;
do not mask effects or declare the level playable. Source-only bounded
comparison data: v74-level09-long-runtime-diagnosis.json. QA isolation controls
are restricted to the scene-route profile. Unit checks: 98 + 12 passed;
Linux unified build succeeded. No game asset, BIOS or raw saved bytes committed.
Unified-profile Bakuu cold-load also completed: 43 valid rows, 13 horizontal input movements, 4 matched canonical samples (v74-unified-bakuu-motion.json).
A separate QA run omitting shared personal-contact projection also stalled at
the same tick; it is not the cause by itself. A stock unified replay captured
both peers' identical original exception EPC 0x80065c58 (native VSync
negative-mode query), SR IEc=0, VBlank pending. The precise stuck original
interrupt callbacks and same EPC are now recorded; no speculative source
or BIOS patch is being asserted. See v74-level09-long-runtime-diagnosis.json.

### v75 — original camera/audio device ownership, Level09 unblocked

After the cloud workspace reset, the exact branch, owned disc+BIOS and
coordinated native checkpoints were recovered. The pinned ICE/WSS runtime
built successfully (linked ICE and WSS present; external WAN not qualified).
A stock HLE-vs-LLE comparison both stopped at the same original VSync EPC.
Read-only instrumentation proved the cause: while running the original
Level09 P2 camera target, a source region triggered CD/SPU audio commands
inside the reversible device-blocking scope. At source tick 78, hardware
writes were blocked, the original CD wait reached its real VSync query,
and the stock uncharged-call budget thawed at 400066/400000 cycles with
`ra=0x80063b10`; the subsequently delivered VBlank ISR could not acknowledge
its real hardware inside the blocked scope. Evidence: v75-level09-audio-thaw.json.

The shared source generator now derives/validates the original XA and SPU
volume branch identities in **all 11 original overlays**, plus Level04's
original sound-only call inside a camera transition. The private camera
replay takes the game's existing non-device branch; actual native camera
math, world, player controller and the canonical game's audio path remain
intact. This prevents a second private view from operating the single shared
CD/SPU device. Per-seat independent soundtrack/cue routing is NOT claimed.
No speculative IRQ fix, disabling the renderer, or wholesale audio disable.
Two independent actual game clients restored the real Level09 ready save,
held actual P2 directional input through 244+ simulation ticks, committed 82
matching actor rows (56 with input-dependent motion) and 40 complete local
world/body/HUD render passes per seat. 49 exact native audio-gate events on
both peers, zero cycle thaws, eight matching canonical digest samples. The
previous failure at 79 is resolved in that run. See
v75-level09-native-camera-owner.json. Diagnostic instrumentation was read-only
and is not needed by the source ownership fix.

Level10 loaded through the same retained original scene menu, constructed the
native second actor at the real constructor, saved identical stock bytes at
tick 1161, and entered gameplay through its original controller. 21 paired
actor samples, P2 travelled 1800+ units, 20 valid full camera commits per
seat, 52 matching canonical digests. See v75-level10-constructor.json and
v75-level10-native-gameplay.json. This is representative original gameplay
smoke coverage, not an entire level playthrough.

A separately guarded three-boss lifecycle candidate derives the real fatal
HP predicates and native death animation completion gates. A source damage
fixture is private LAN QA only, not a shipping feature. Early Kryll run
observed native P2 already dead in the old motion snapshot (HP -1), a source
P1 damage call, one native retry, 22 original death-pose waits and 19 actual
P2 horizontal source movements while P1 waited, followed by a natural P2
fatal event and a second native retry. The initial test's expected-survivor
assertion failed because the survivor actually died; retain the genuine
observations as an incomplete test, do not claim all-boss lifecycle or combat.
The ordinary unified build does not yet enable the unqualified lifecycle
candidate. Subsequent controlled source tests must cover both seat orders,
all bosses, actual original retry and resulting arena state.
Bakuu's controlled native damage fixture subsequently passed: P1 original
fatal damage at tick 68, source death wait, 28 native P2 movement samples,
second source damage at tick 188, native both-dead retry admitted and
original HP/state restored at tick 192, both private death bits cleared and
P2 reseeded; matching digests. See v75-bakuu-lifecycle.json. This tests the
source lifecycle policy, not the actual boss hit/finish/camera routes.
Gladiator's opposite seat order also passed the controlled source damage
fixture: P2 fatal at tick 66, the original P1 continued moving while P2's
source motion was frozen, P1 fatal at 135, original retry admitted at 213,
HP/state restored tick 220 and P2 reseeded; both death bits cleared. See
v75-gladiator-lifecycle.json. Survivor victory and all actual shared combat
hit routes remain to be qualified; do not enable the development candidate
as a finished boss implementation.

Level11 actual source menu route loaded its real constructor and saved
identical coordinated stock bytes at tick 1144; original P2 movement and
both independent local cameras qualified, 21 paired actor rows, 20 valid
render commits per seat and 50 matched canonical samples. See
v75-level11-native-gameplay.json and v75-level11-constructor.json.

A second cold 244+ tick run on the ordinary unified online build with the
stock pinned runtime (all investigation-only instrumentation removed)
repeated the Level09 fix, including 82 matching native actor rows and 41
complete local render passes per seat. Coordinated original playable save
at tick 249, exact matching bytes, second actor step 85, HP255. See
v75-level09-clean-unified.json and v75-level09-playable-save.json.
A private public-only build dependency cache was retained to avoid cloning
and downloading the same tools every disposable-cloud reset. Archive name
BTJ-public-build-dependencies-v75.tar.gz (SHA256
ad4b77c9f8c3ad6b05d2c24164d6e45033f9b64129bdc05552a47cb8ccfae431),
contains local public toolchain/GL headers and public Git object metadata,
NOT owned original disc/BIOS, generated game code, binaries or savestates.
The optional BTJ_PUBLIC_GIT_CACHE path was validated by a fresh copy and
no-fetch submodule checkout of the exact four source pins; standard recovery
revision checks still apply. The actual retail input is still required.

### v76 — original three-boss death/wait and joint retry integrated
The revised native Kryll source-constructor test also passed: native P1 fatal
at tick 68; waiting P1's original final death-pose frame; 16 live P2 movement
samples; native P2 fatal and joint retry at 154, actual original HP and P2
reseed at 157. Together with the Bakuu and opposite Gladiator seat order
receipts, this qualifies the native death/wait/joint-retry boundary across
all three arenas under the controlled native damage fixture. The unified
development build now includes the guarded lifecycle (without the input
fixture; new v76 compatibility ID). A no-fixture build also kept the retained
original already-dead P2 frozen while P1 continued for 61 ticks, matching
canonical samples. This is not a full boss combat/victory/camera qualification;
actual living-survivor finish and shared boss effects still need verification.
Level07 also reached the original 15-node constructor from the retained
source menu; a coordinated native constructor save is retained. The complete
playable source smoke result is separate (do not infer it from constructor).
The complete Level07 source-route smoke then passed: 21 matching actor samples,
10 valid independent camera passes per seat, 52 matching canonical samples,
actual native P2 movement and an identical coordinated stock playable save at
1652. See v76-level07-native-gameplay.json and v76-level07-playable-save.json.

### v77 — actual rollback episode, shared checkpoint autosave, survivor victory
This integrates the existing native PSXRecomp rollback path into the unified
campaign development profile instead of adding a second network engine. The
pinned earlier runtime demonstrably refused a real mispredict at tick72
(`no confirmed snap`, retained range 16..80, HC7) and the two real Level07
machines diverged from sample96. See v77-prior-pinned-rollback-refusal.json.
Reused five existing upstream PSXRecomp repairs with only pinned-context
adaptations (reserve-seat trace hunk, older media guard, equivalent existing
collective transfer phase):
- [host timeline reset after load](https://github.com/RetroPortingToolKit/psxrecomp/commit/9931615aa4a4495df8421d50ce0bca72237aa0ca)
- [confirmed executed-input lineage](https://github.com/RetroPortingToolKit/psxrecomp/commit/beb29446536d96a6a73972bc930704e0b6950ae9)
- [omitted-frame progression](https://github.com/RetroPortingToolKit/psxrecomp/commit/f08afbf7d3bb2c5ad07fdf653bfe9d23d8bd3c24)
- [post-movie gap re-prime](https://github.com/RetroPortingToolKit/psxrecomp/commit/861b8d3cad3178a5bad48a7bb8ecf74ca9f4536b)
- [retained agreed pin load](https://github.com/RetroPortingToolKit/psxrecomp/commit/39520e2a6dbf5a99bb24a205a2ae7aa548d20a58)
The actual source commit-lineage fixture adapted to this exact combined
source passed, including execution ancestry/promotion/replay/real mismatch.
A real two-client Level07 stock load in the unified ICE/WSS-linked build,
LAN datagram simulator 120ms one-way, +/-30ms jitter, 5% loss, changing
physical input from both seats: actual late P2 input caused epoch8, original
stock snapshot loaded at80 on both, re-simulated 80..88, matching POST
851ec753 and both episode commit88, then continued through tick288+ with
all sampled live canonical digests matching. One post-action confirmed
sample in that first run; the separate stricter repeat passed six confirmed
samples 192..352 with both frontiers beyond 360, no additional resim needed.
A 210ms one-way, +/-120 jitter, 8% loss run separately matched all sampled
state and three confirmed post-action samples without an episode. A repeat
stress run did not complete startup, and a Level09 impaired cold-load run
hit simulator overflow and boot digest mismatch. Zero delay debug mode
failed admission; it is not a shipping setting. This is actual game
rollback under controlled localhost impairment, not Internet/WAN, across
all levels or high-latency guarantee. Separate delay-sync regression with
actual Level07 independent native camera outputs and movement passed.

One source-derived contact adapter now covers all three boss arenas, using
native contact/eligibility and original HP debit calls, no replacement combat.
Bakuu: 44 matched native contact passes, 34 motion inputs, 33 native world
moves, no actual HP hit in that route. Kryll: 39 matched contacts, real
native damage to P2 only (64 to -1, P1 remained64) and original dead wait.
Five original Kryll/Bakuu aim sites use source nearest living player inputs
to the original angle routine. Kryll reverse input route observed 44 matched
source aim rows, 25 choosing the remote living actor. Bakuu candidate
heading site was not reached; do not claim its targeting runtime qualification.
Original shared boss attack/victory effects and independent boss views remain.

Gladiator: two opposite controlled source damage/chain coordinate fixtures
from the authentic four-valve checkpoint. If P2 dead, P1 source chain admitted
at76. If P1 dead, native death state skipped the original contact section;
only after the living P2 actually reached native state16, open the two exact
original contact gates, then original chain admission and state16 at73. Both
cases reached the native results and required both confirmations. Death bits
stayed set (1/1 or 2/2) through confirmation; both peers matched 15 canonical
samples and no mid-battle revival. See v77-gladiator-survivor-dead{0,1}.json.
The explicit combined damage/placement fixture requires private LAN profile.

The original checkpoint contact source now observes genuine P1 as well as
projected P2 activations across the eleven main overlays; P1 coordinate and
base inputs are never replaced during the normal source checkpoint route.
Host-only autosave requests the existing stock coordinated SAVE slot0 only
after the source event's canonical tick is confirmed and the stock transfer
and rollback owners are idle; no manual save RPC by the test. The independent
existing btj-coop-v1 save namespace is retained. Controlled real Level02
checkpoint #416 activated separately by P1 and P2; exact source state1/timer128
and checkpoint coordinate payload in both, one stock save target86 (two
byte-identical save files per case), slot9 untouched. Both actual autosaves
were cold-loaded in the non-placement unified build via slot0; native actor
state returned and input moved again, 25 matching actor rows and three
canonical digests in each. See v77-checkpoint-autosave-seat{0,1}*.json.
Result-panel autosave candidate reuses original result bonus and source
clear-frame call (one exact helper per main overlay), before either ready
confirmation. Runtime result-panel qualification pending; no claim of all
boss/solo autosaves, user-facing Continue accessibility, or removal of debug
savestate controls. No proprietary inputs or private snapshots in Git.

Automated source/profile tests: 104 + 12 passed. Final release is not yet a
complete campaign: boss rendering and remaining shared combat/victory,
full original handoffs, stable real WAN and user-facing online flow remain.

Follow-up runtime receipts: the exact original per-overlay result clear-frame
helper resolves the result-panel autosave (the regular gameplay flip is not
called in that panel). Actual Level02 native bonus at136, automatic source
result SAVE at251, both stock slot0 saves byte-identical (1,836,416 bytes),
completed before any ready input; first confirmation293 waited, second320
admitted. Evidence v77-result-autosave.json. The two checkpoint slot0 cold
resume receipts are also retained. Level09 clean stock rollback-mode run
(no impairment) passed 12 changing inputs, reached352+, confirmed samples
224,256,288,320, both resolved351 and no desync. This resolves the clean
Level09 rollback-mode check, not the failed overflowing impairment test.

### v78 — original boss cameras and native scene views; local GPU isolation

The existing original-motion scope now also captures a compact private
original camera bank for each of the three boss overlays. Kryll/Bakuu use
their own original region selectors and follow-camera calls; Gladiator uses
the original selector and exact inline follow span. No new camera geometry,
physics or boss logic. Native camera selection and smoothing remain in the
original functions; the actor arena and state provider retain the per-seat
camera bank for cold load and rollback. Retry clears the private camera.

The local presentation path reuses pinned PSXRecomp's draw-entry replay and
own-view transaction (see upstream [RENDER_PASSES.md](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/docs/RENDER_PASSES.md)).
Stock boss frame spans are guarded against the real overlays. The original
body renderer inserts the other native Harry's original model/pose into
the native ordering table. The boss double-buffered loop submits the
previous frame's tables while constructing the current frame; the local
pass instead submits the two exact current source tables, retaining the
native scene/model/HUD packets. Render-time SDK waits cannot advance
frozen guest time. The existing GPU linked-list DMA path drains those
native packet chains in the isolated pass; late direct text/flip timing
does not run in this replay. No proprietary content is committed.

Actual Bakuu pre-fix local render produced valid image/packet output but
canonical RAM and AV digests disagreed from tick32. Direct measurement
showed original SDK commands also wrote authoritative software VRAM
despite GL rollback. Explicit raw VRAM restoration re-established the
canonical checks; the final fix belongs to the existing PSXRecomp local
view checkpoint (CPU VRAM capture/restore through ordinary and watchdog
landings, included in restore verifier; no change to stereo/solo modes).
Both actual independent Bakuu images now commit with 26 valid passes each,
27 matched original camera calculations, state digests equal at 0/32/64,
zero verifier mismatches. Distinct actual presented PNG hashes retained.
Kryll likewise passes 25 valid scene images per seat, 27 matched original
camera calculations, identical canonical samples 0/32/64, distinct local
presented images. No synthetic room geometry, no assumed camera based on
player proximity. The source result and remaining full shared combat
mechanics still need work; these are source-scene image smoke tests, not
complete battles or per-seat final HUD qualification.

The user reaffirmed that the complete online campaign takes precedence.
Optional LAN/split-screen, UI/graphics and other port features follow.
Text/voice chat and a level editor/community marketplace are not wanted.
Zero Frame is deferred until the entire Pitfall project is complete.
Gladiator's original inline camera and scene likewise passed native two-seat
view smoke from the authentic retained original checkpoint. See
v78-gladiator-native-view.json. All three source arenas use one shared
adapter; exact counts in their receipts. Source tests: 108 + 12 passed.
Ordinary Level07 regression on the same rebuilt unified native executable
also passed after a cold stock restore: 12 original full scene/HUD views
per seat, 25 paired actor rows, matching canonical samples 0/32/64 and
zero verifier mismatches. See v78-level07-native-view-regression.json.

## Native co-op v79 — Kryll's original cannon and personal reserves

Online co-op remains the critical path. No new gameplay engine, replacement boss AI, second cannon model, graphics enhancements or unrelated features. The user clarified that both Harrys must be able to occupy the same authored cannon and fire independently: one shared world and projectile pool, separate stocks/cooldowns and a common encounter. Shared steering gives P1's simultaneous steering input precedence, otherwise P2 can steer. The new native source integration is on the existing campaign profile, not a release claim.

- Source cannon controller, original model update, projectile allocator and ammo debit were identified in the owned Kryll overlay. The original source model update is reused in the isolated P2 scope when the cannon is culled on P1's side; only the exact factory-produced projectile record, validated rail coordinate, and personal reserve are committed. The source projectile simulation and source boss hit handler remain canonical.
- Verified private LAN controlled source starting state with original in-game executable: P1 stock 4, P2 stock 5. Three ordinary P2 fire edges allocate original slots 0/1/2, reducing P2 to 2 while P1 stays 4; both confirmed samples 0/32/64/96/128 agree. Source geometry valid at 23 matched steps. Receipt: `coop/evidence/v79-kryll-personal-stock.json`.
- Actual original authored ammo script: controlled availability and placement at original type-4 mechanism 7, actual source contact reports 7; original script consumes the condition and grants 5 to seat 1, seat 0 remains 0; hashes 0/32/64/96 agree. No ammo grant was injected. Receipt: `coop/evidence/v79-kryll-source-ammo.json`. Natural traversal and later alternating pickups still require qualification.
- All three original HUD function call pairs are bound to seat 1's local health field just for the source draw and restored. At Kryll 40 original seat-1 HUD calls were witnessed at equal HP 64; independent differing HP and the other bosses still need runtime confirmation. UI polish is not part of this milestone.
- OpenGL source replay emitted one invalid local GPU command during three-shot exercise. The stock render transaction now rolls back that *local presentation* fault without stopping canonical simulation, then subsequent local frames succeed. The erroneous frame remains rejected, not a render-correctness pass. Canonical GPU errors still halt normally. Receipt `coop/evidence/v79-kryll-native-scene-guard.json`.
- First simultaneous test reached both controlled cannon modes but pressed fire during an authored input-disable interval (failed receipt retained). Second source run waited until both original operator modes were live: two ordinary fire presses per operator, final personal stocks 2/3 from 4/5, P2 source allocator slots 0 and 2, both peers agree at 0/32/64/96/128/160. Receipt `coop/evidence/v79-kryll-dual-fire.json`. Software renderer used for this particular dual test. Separate normal, no-fixture OpenGL Kryll regression passed 25/25 independent source views on both seats, 27 matched camera rows, zero verification mismatches, distinct output hashes. Receipt `coop/evidence/v79-kryll-normal-regression.json`. Natural mounting/ejection, visibility of both players' actual shots in both local OpenGL views, full source boss hit/victory and final boss progression still require qualification. No full online campaign claim.
- All 124 automatic tests pass (112 + 12), recovery script syntax and Git diff check passed. Unified build without fixtures links. Runtime test receipts distinguish setup from play. References: PSXRecomp stock NETPLAY docs (https://github.com/RetroPortingToolKit/psxrecomp/blob/master/docs/NETPLAY.md) and MegaManX4Recomp source coexistence example (https://github.com/mstan/MegaManX4Recomp/blob/master/docs/PLAYTESTING.md). No retail data or executable published, no schedules.

Downstream UI requirements (not implemented here): preserve original live menu and art; Continue only when a save exists, then New Game, Load Game, Online Co-op, Cheats only after full solo / both players' completed co-op campaign, Options, Exit to Desktop instead of demo. Load Game includes saves and locked/unlocked level tiles. Both co-op seats confirm start/continue/load; local Options changes and original character menu animations remain visible together. P2P first, no persistent separate hosted game server and no network activation in solo. Finish online campaign before optional LAN/split-screen, modest achievements, color-only Harry/pickaxe customization; no Mira skin, chat, user-level editor, or Zero Frame until Pitfall is complete.

## Native co-op v80 — original Kryll victory and final-boss contact

Online co-op remains the critical path. No replacement enemy AI, scripted victory or extra character mechanics. Existing native source controllers, actor projection, projectile allocator, authored encounter rules, PSXRecomp coordinated saves and original result handlers are reused.

- Kryll's Fire Djinn opener is stage-gated by the source encounter. The original source contact handler increments the existing enemy hit tally and sets the original hit-recovery value; only that exact shared delta from P2 is committed after restoring its private actor context. The enemy animation, death and phase progression run once canonically. The owned retail source encounter requires three Djinn melee hits, then authored cannon hit counts 3/6/7; seven, not six, opens the victory script. Both seats use the one original cannon and their existing personal magazine/cooldown; the source encounter checks stock of the active operator(s).
- On the actual two-peer private LAN qualification, three ordinary P2 melee attacks at controlled native contact coordinates killed the Fire Djinn; the original enemy active flag became 0 and the native encounter advanced from stage 0 to 2. Controlled initial original cannon modes and distinct stocks (4/5), actual physical firing, and placement of already-created native projectiles at source live collision joints produced seven accepted hits. Original stage progression 2/3/4/5 and victory outcome 2 were observed. No enemy damage, hit counter, phase or victory was directly injected by the fixture. The separate native camera/render smoke tests run without fixtures. See `coop/evidence/v80-kryll-source-victory.json`. Natural traversal and gun mounting/ejection are not yet certified.
- Source result confirmation now reuses the established native two-seat vote for Gladiator, Kryll and Scourge and the existing host-only confirmed result autosave. Kryll original victory autosave in separate co-op slot 0 was actually coordinated at simulation 1082, 1,901,097 bytes, identical SHA-256 on both peers. A fresh no-fixture build restored that actual save; P2 alone set readiness mask 2 without admission, then P1 set mask 3 and the original source Continue branch admitted. Matching canonical samples continued after admission. The following scene constructor still needs separate confirmation. Receipts: `v80-kryll-result-autosave.json`, `v80-kryll-result-vote.json`.
- Scourge source collision compares authored model joints using the active native camera origin. Rebase the source-listed valid joints into the projected actor's view; accept only the native shared hit increment, recovery 20, and original effect-factory output. Canonical phases remain original. Controlled positional contact with actual P2 physical attack yielded one accepted hit and original impact, with confirmed canonical samples matching. The subsequent original flight/invulnerability window did not reopen within the first qualification; the first three-hit phase and full victory remain unqualified. See `v80-scourge-first-contact.json`. A follow-up diagnostic records the original authored variables, rather than skipping the flight state.
- Both normal unmodified-input boss profiles were freshly checked on real restored state: Kryll and Scourge each have 26/26 valid independent local native scene renders per seat, 28 matched native camera rows, matching canonical samples 0/32/64 and zero render/state verification differences. Receipts `v80-kryll-normal-regression.json`, `v80-scourge-normal-regression.json`. The final no-fixture native binary links after guarded survivor recovery handling and fixture cleanup; the survivor-specific melee timer behavior has not yet been requalified.
- 128 automated tests (116 + 12), shell syntax and Git diff check passed. All fixture-specific behavior is private LAN QA build guarded, not enabled in the ordinary campaign. No retail data or executable published, no schedules. Next: source post-Kryll constructor, complete Scourge phases, natural cannon entry/exit and the remaining campaign/online session tests (WAN, drop-in/drop-out, user-facing co-op flow). No cosmetic or unrelated work before online co-op.

## Native co-op v81 — survivor-safe authored boss script

- Actual Scourge run with two accepted native P2 hits uncovered an independent authored Restart Point rule: P1 reached original fatal mode 19 at tick 1298, and the original script reset the common hit count to zero while P2 still lived. The already guarded original controller retry branch alone could not prevent that independent script action. The pre-fix receipt is preserved as a failed full-phase qualification, not a pass.
- Source-derived fix at the existing original AI condition comparison: when exactly the primary seat is dead, evaluate its native actor-mode operand from the *actual surviving P2 bank*. Keep authored conditions/comparators/actions and boss update unchanged; both-dead continues through the original reset. Scourge's packed source expression site and Kryll's existing expression site use their original operand widths. No world hit or phase resets are synthesized.
- Actual two-peer qualification restored the prior coordinated source hit-1 save, invoked the original fatal damage routine for seat 0 (controlled QA), and left P2 alive. Source fatal mode 19, dead-mask 1, common hit count 1 and P2 HP 64 persisted through 240+ simulation ticks including held death animation. Ten matching canonical samples; matching script comparisons repeatedly saw the surviving actor. See `v81-scourge-survivor.json`; this tests the specific regression, not the entire final fight. A real second authored hit and byte-identical internal development-only checkpoint were retained, allowing subsequent phase tests to resume without repeating the opener. This is not a player mid-boss save.
- Longer source post-Kryll qualification completed: both restored clients accepted Continue, played the actual original transition, then the native main-level 08 constructor ran with previous=13, generation=2, carry=1, P2 root=9f000080 on both peers. 56 matching canonical samples (0 through 1760), no injected route or level change. Receipt v81-kryll-original-next-scene.json. Scourge phase qualification remains ongoing from the retained real second-hit checkpoint. Subsequent optional work stays deferred. 129 automatic tests (117 + 12), generated source contract matches, native compilation, shell syntax and diff checks pass.
- Source-only cannon-entry improvement: original mount uses native cannon vertices before its controller assigns mechanism index 9. The source geometry refresh is now also eligible for the original directional jump/contact gate and mounting animation, without assigning mode or contact. Normal binary compiles; natural mounting is still not runtime-qualified. Do not count this as a completed feature.

## Native co-op v82 — real surviving player completes Scourge's first phase

- Following the authentic second-hit source checkpoint, the natural fight killed P1 at tick 698. The v81 source condition operand fix preserved both native hits but exposed a second independent original gate: fatal damage clears gp+0x158, skipping the stock world/object/effect update block. The authored flight timer stopped at 7 even while P2 still lived. Failed before-fix receipt `v82-scourge-world-freeze-before-fix.json`.
- Source site 0x8001bda8 is now identity-bound to the original shared world update branch. When exactly the original primary is dead and the actual secondary survives (outside pause/menu), admit the original block by its branch operand. Do not revive P1, duplicate world updates, rewrite timers or replace the authored encounter. The ordinary original personal death/contact gates remain authoritative.
- Actual two-peer replay from the authenticated second-hit checkpoint: P1 died naturally again at tick 698, source latch 1, common hits 2. Original flight timer advanced from 7 to 19 and reopened the source vulnerability window. The surviving P2's actual physical melee input at controlled native contact coordinates caused the original third hit at tick 1498, with original recovery/impact. The source encounter advanced to phase 3 with three hits and P1 still in fatal mode. 51 matching canonical samples; development-only coordinated hit-3 checkpoint at 1523 retained, identical 1,775,401-byte save. Receipts `v82-scourge-survivor-first-phase.json`, `v82-scourge-third-hit-qa-save.json`. Further physical phase transitions and full victory remain pending.
- Both-dead regression with restored real second-hit checkpoint: actual controlled source damage to each seat in turn, original death animation waits with survivor movement, retry admitted only at mask 3, source retry returns fresh HP 64 and reset mask/generation. Seven canonical samples match. `v82-scourge-both-dead.json`.
- Normal no-fixture source OpenGL restore of actual differing health: 27/27 valid original local scene draws each, 27 matching independent camera rows, 24 original P2 HUD calls with native P1 HP 32 and displayed P2 HP 64, zero verification mismatches. See `v82-scourge-independent-hud.json`. This directly validates personal HUD levels, not only same-health cases.
- Private actual native Kryll opening phase-2 checkpoint now retained after three source melee hits and real authored progression, before cannon modes/reserves. This avoids replaying the opening while qualifying original natural mount and exit. `v82-kryll-opening-qa-save.json`. A separate private controlled platform-position fixture (no mode/index/stock assignment) is being used to test the original directional jump/mount gate. No natural mounting certification yet.
- 129 automatic tests (117 + 12), generated source contract, normal no-fixture native link, shell syntax and diff check pass. No retail data or executable published, no schedules. Continue Scourge from retained third-hit checkpoint; no cosmetic work.

## Native co-op v83 — preserve original scripted player motion and region operands

- The original boss controller keeps advancing authored motion/animation during brief input disables. Once the second actor has been initialized, run its same original controller and movement with neutral pad during this interval, rather than freezing its state. Keep initial intro and menu gates. A dead primary cannot provide gameplay input but its original result/menu controls remain available.
- For Scourge's survivor-dependent source script conditions use the actual private actor mode, animation frame, HP and actor state, plus the original camera selector's existing private region result (no duplicate lookup and no new encounter rules). The shared world branch tests actual fatal HP even if the primary's source scripted animation changes its mode.
- Two native peers restored the real third-hit checkpoint. Both source controllers produced the native chute modes 27/25. Controlled positional contact with the original authored region 21 produced the existing source phase-3-to-4 rule with unchanged hit count 3 and survivor mask 1, all 15 confirmed sampled hashes matching. The genuine source state was retained identically. Receipts `v83-scourge-authored-region-transition.json`, `v83-scourge-section2-qa-save.json`.
- The separate natural traversal attempt established a real outstanding issue: native chute frame counter progresses but neither actor has moving support and P2 z stays 10497 without external placement. Receipt `v83-scourge-natural-ride-limit.json` is a controlled transition success, **not** an unassisted ride pass. Restoring phase 4 also returned to phase 3 without reaching the next combat window: no claim of second combat round or final victory. Resolve the original source chute movement and transition, not by manufacturing new phase or hit-count state.
- The natural Kryll opening approach test also did not enter the cannon in a safe actor mode; remains pending. 129 automatic tests (117 + 12), recovery shell syntax, diff check and unified source build without fixtures passed. Existing source/data and private test checkpoints remain local.
- Normal uninstrumented-source OpenGL restore of pre-transition checkpoint: 27/27 valid original local views for each seat, 27 independently positioned cameras, matching common hashes, zero verifier mismatches. `v83-scourge-normal-regression.json`.

## Native co-op v84 — authentic Scourge chute traversal using the original conveyor

- Source audit: the native stage-3 chute begins at tile row 12, forward lanes 6–8, and extends through row 62. The previous P2 location was row 10, behind the actual conveyor. Source `0x80025cd8` applies the authored displacement; the original lane comparison reads X published at `0x80026598`. Derived facts without source asset bytes: `v84-scourge-source-conveyor-contract.json`.
- At the exact original shared Leave Section animation-41 command (or only pre-entrance mode-25 recovery), align a living player who is off the route to a verified original forward tile at the actual entry. This is a shared scripted scene entry only; do not make a new chute, alter source velocity, damage, switches, timer or authored phases, or revive a dead player. P2 uses the existing private actor-region validation; the survivor's authored lane comparisons use its existing original X value.
- Normal no-fixture source software replay from the real third-hit checkpoint: original P2 animation and conveyor crossed from z=12,352 to 63,110, with ordinary left pad and native jump buttons over actual broken floor flags. Three original jump presses, no exit placement, original region 21 at tick 779 accepted phase 4; hits=3 and dead mask=1, 25 matching canonical samples. Identical ordinary coordinated QA save at tick 787. `v84-scourge-native-chute-route.json`, `v84-scourge-native-chute-save.json`. This verifies the actual first route, not a phase-4-to-6 win.
- Restoring that genuine phase-4 state shows an outstanding next problem: original jump-to-arena animation switches to actor mode 5 and source fallback returns phase 3 before combat phase 6. Keep the authentic checkpoint, audit the original contact/animation at the phase boundary. No full boss or campaign completion claim.
- No-fixture OpenGL restore of pre-transition checkpoint: 27/27 valid original local scene draws per seat, 27 independent camera rows, zero verifier mismatches, same canonical samples, distinct presentation images. `v84-scourge-normal-regression.json`. 130 automatic tests (118 + 12), ordinary native compilation, recovery shell syntax and diff checks pass. No schedules and no retail asset/snapshot publication.

## Native co-op v85 — complete second Scourge combat round through the original transition

- Source audit found the original boss world had two primary-specific dependencies after death: the native mechanism refresh gate (0x8001bc20) and original XYZ subtraction operands for source boss distances (0x80023a3c/54/70). Bind them to the actual surviving native actor while retaining the original multiply, shift, distance stores, AI and world update. No replacement boss or additional authoritative update. `v85-scourge-distance-before-mechanism.json` records how the native second-section fall reached phase 5 but read an uninitialized model vertex before the native mechanism refresh was integrated.
- Reuse the stock mechanism renderer 0x8001f464 in the isolated P2 actor/camera transaction when the original native attachment exists. The authentic mechanism-13 vertex was initially 0xCDCDCDCD, and the original source renderer populated its real coordinates. Keep the refresh while attached during combat too; reject an invalid projected geometry result instead of committing it. The original source Set Harry to Fall request (global 223=13, actual authored type 22) aligns the independently controlled living actor to the original mechanism center before the source attachment/landing; no new platform or fall mechanic.
- Source authored choreography: first chute's original approach tile is row 11, then stock conveyor begins at row 12. Earlier entrance on the conveyor reached source region 21 at Baku frame 209, skipping the earlier authored End-of-Line rule at frame 215. The corrected original approach was independently traversed using native move/jump input, and the exact source region-21 condition now retains early arrival until the original timer action has completed. Canonical rollback/snapshot latch, no scripted timer or phase writes; actual early arrival wait frame 209 and admission frame -1, then source phase 6. Receipts `v85-scourge-authored-approach-route.json`, `v85-scourge-original-exit-order.json`, `v85-scourge-early-exit-before-fix.json`, `v85-scourge-final-transition.json`.
- From real source phase-4 checkpoint the survivor completed original animation 42, original phase 5 fall/landing, native Baku transformation and native combat phase 6. At phase 6 actor XYZ approximately 7680/9040/65098, HP 32, P1 dead mask 1, hits 3. Stable normal source retained identical QA snapshot; see `v85-scourge-round2-stable.json`, `v85-scourge-round2-save.json`, `v85-scourge-pre-exit-save.json`.
- The original shared boss model/frame world was previously anchored to the dead primary's offscreen camera. Reuse the exact already-calculated living P2 native camera at the original frame-start boundary while P1 is dead; this gives the dead seat a spectator view, leaves the living seat's native camera and both personal HUDs intact. Actual phase-6 OpenGL replay improved from 0/25 valid local view frames and 15 verifier mismatches on the dead seat to 25/25 good frames per client, 0 verifier mismatches, matching confirmed state and same spectator image. `v85-scourge-dead-view-before-fix.json`, `v85-scourge-survivor-view.json`.
- This shared native camera also made the original boss hit-joint geometry valid in the second arena. Controlled original positional hit-boundary test (no hit/phase/timer writes) using actual P2 physical attack edges: source hits 3→4 tick 67, 4→5 tick 105, 5→6 tick 156 with native recovery and impact factory. Source advances to phase 7, both peers report six hits, seven matching canonical samples; private original QA checkpoint retained at tick 162. `v85-scourge-round2-hits.json`, `v85-scourge-sixth-hit-save.json`. Next: the original second chute and final combat round. No full boss or campaign completion claim.
- 130 automatic tests (118 + 12), generated source contract, normal no-fixture build, shell and diff checks pass. No schedules and no copyrighted disc/BIOS/snapshot data published.
