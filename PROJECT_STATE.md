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
