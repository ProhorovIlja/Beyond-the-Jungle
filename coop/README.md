# Native Pitfall 3D two-seat investigation (2026-12-31)

**Not a playable co-op build.** This branch starts integration against the actual owned-input PSXRecomp title, not the Godot recreation or the E01–E12 isolated exercises. No released executable or existing installation is changed. No game code, disc, BIOS, assets, saves, generated files or binaries are committed.

## Audit and decision

Base `enhancements-foundation` at `ae96b6f67125026220f7b6e0e64226872d3bc520`; main `edaed38dc550fe11e775ccf6532543dbf7ed3600`; original-traversal-lab `eb227ab2fe07d2990c34649aa72dbfb4608a325f`. The latter is not evidence of original native campaign gameplay. The user's installed title build is not on this computer.

| E stage | What exists | Real integration status |
|---|---|---|
| E01 | generic team rules, distinct player values, persistence | no native actor or gameplay events |
| E02 | typed menu/save/video ABI | callback wiring not live |
| E03 | canonical rule state/epoch/revision snapshots | no authoritative guest-memory state |
| E04 | checkpoint policy / sidecar | not native campaign restore |
| E05 | local menu input profiles | not separate original gameplay inputs |
| E06 | appearance editor | deferred |
| E07 | ready/pause/transition coordinator | no actual game tick barrier |
| E08 | HUD/render anchor/latency | deferred |
| E09 | audio player and volume bridge | deferred |
| E10 | camera comfort, graphics selection | not separate camera logic |
| E11 | bounded reconnect/control intent | no authenticated live transport or actor |
| E12 | passive diagnostic metrics and ABI readback | no native gameplay modification |

Do not add another generic game state or transport. Use actual runtime transport and native gameplay memory. E01/E03/E04/E07/E11 can be reconsidered only when concrete original-game hooks exist; no duplicate source of truth.

### Exact upstream references

- [Pitfall kit v0.1.2](https://github.com/alexbeavs-ps1-ports/pitfall-3d-beyond-the-jungle-recomp/tree/83a06efaa803dfcabbfac3c2ff0698998b1504b7) (checked out, tag resolves to this SHA; VERSION file still says 0.1.1). PolyForm Noncommercial 1.0.0, scaffold notices also apply. It has a partial symbol map with only BootEntry; generated game code is local-only. CMake forces PSX_NETPLAY OFF, MAX_PLAYERS 1, game.toml players=1. The source kit does not contain a verified playable campaign or co-op.
- [PSXRecomp exact pin](https://github.com/RetroPortingToolKit/psxrecomp/tree/2bd04c41b43ff561c164bbf2810fd2eb58c5f570) (checked out from kit's Alexbeav fork; noncommercial license). See [NETPLAY.md](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/docs/NETPLAY.md), [mod_plugins.h](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/include/mod_plugins.h), [mod_netplay.h](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/include/mod_netplay.h), [sio.h](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/include/sio.h). Runtime can route physical and remote seat inputs to independent ports; function/instruction/memory hooks and local-view render sandbox are present. Hook addresses and instruction residency must be verified per overlay; ordinary offline mod plan is cleared in netplay, so co-op needs executable-owned profile. A state digest alone is not a snapshot provider. Do not opt into rollback/savestates before all mutable gameplay state is captured/restored correctly. Recomp-ui pin `11918821052db9d29f741cddce8f70ac43fe5731` (MIT).
- [recomp-net pin](https://github.com/RetroPortingToolKit/recomp-net/tree/7a4d330ecf995b881d167234da3c0b01675fd512) and [retcomm-rbengine pin](https://github.com/RetroPortingToolKit/retcomm-rbengine/tree/28a2a472986a7d692d0378a22e756b0936413507), both MIT. Delay-sync and LAN/direct UDP in recomp-net, optional libjuice ICE/STUN/TURN path via lobby signaling; runtime owns tick admission, compatibility, rollback and canonical state. Prefer these rather than inserting a second competing network engine. SteamNetworkingSockets [source](https://github.com/ValveSoftware/GameNetworkingSockets) is a possible transport alternative, not a second-actor solution and would duplicate native integration at this stage.
- [MegaManX4Recomp](https://github.com/mstan/MegaManX4Recomp/tree/4cd9fd9ff0da6b927e51ac374dc4525434398441) is the closest precedent: inspected title-specific `src/mods/mmx4_coop_plugin.c`, memory/context, split/render hooks, native seat input, diagnostics, snapshot profile and default-disabled mod manifest. It runs one world with a second native actor pass, not two copies loosely synchronized. Its exact addresses and state layout are X4-only and framework pin differs (`c446068e...`); no code copied. [Playtesting](https://github.com/mstan/MegaManX4Recomp/blob/master/docs/PLAYTESTING.md) documents independent input and separate cameras as experimental, not universal support.

## Actual original title integration

`psxrecomp-two-seat-probe.patch` applies to the exact upstream v0.1.2 kit (with its licenses and notices intact), **only in a fresh disposable checkout**. It sets PSX_NETPLAY before runtime.cmake, checks the real library and rollback-engine CMake flags rather than silently accepting stubs, selects two native pad seats in both CMake and game.toml, isolates lobby version, and defaults lobby URL to loopback (no publication to shared server; environment override still exists). Original disc/BIOS compatibility gates and other build options unchanged. It carries no gameplay patch. Do not copy it into the user's existing working build. This is intentionally a transport qualification build only.

`probe_level01_input.py` reads the original Level 01 overlay directly from locally supplied full BIN/ordered fragments, checks disc and overlay hashes against existing inventory, matches three original instruction ranges to live native RAM, and observes same-frame GP and pad inputs over the **existing** debug port. It has no guest writes/injections, no external connection and exports no original code. Refuses wrong code identity or a changing CPU context. One sample is not proof of independent actors. See the follow-up below for the pinned runtime frame-history API.

## First actual player blocker

Existing repository static findings (not rerun against retail code here):
- Level 01 `0x8004e9e4` decodes four bytes at `0x8010ddea/b`, `0x8010de0e/f`, including a secondary buffer into upper 16 bits, and writes GP+0x7e0. The registration of both buffers has not been traced. Do **not** assume P2 is independently consumed.
- `0x800204d4–0x80020534` copies old packed state into GP+0x688, produces low 16-bit held GP+0x620 and rising edges GP+0x704. Candidate P2 high bits therefore do not by themselves establish separate gameplay. Existing `native/src/controller_decode.rs` confirms byte order, not original actor movement.
- Animation dispatch at `0x8002cc80` reads GP+0x1d0 and writes other shared GP state; stage 317 also identifies GP+0x1cc, GP+0x1b8 and position pointers. These are candidate fields, not a complete per-actor region. E10 camera filter cannot create a camera target or independently render 3D geometry.
- `aot/executable-inventory.json` records separately loaded level, boss, shell, movie executables, many at 0x80018000. A raw absolute address that is valid in Level 01 can name different code in another overlay. Do not hook globally without identity/residency; use per-overlay anchors and refuse unknown layouts.

### Ordered implementation gates (no cosmetics)

1. Build the disposable native kit with pinned dependencies; confirm solo Level 01 boot and no dispatch misses affecting gameplay. Confirm two physical controllers reach distinct SIO seats and which guest buffer is fed. Probe original GP/edge behavior, find the actual actor allocator, object list and update/render call graph. Do not replace original movement with approximate Godot physics.
2. Build the smallest Level 01 native co-op hook: P2 actor allocation or separately owned context, independent held/pressed inputs; keep one original world update per tick. Trace each native player read/write dependency (health/lives, position, velocity, animation, collision, attachments, projectiles, pickups, triggers) and avoid rerunning shared timers/AI. P2 native pose and rendering must be visible to P1; verify movement in both orders, neutral P1 while P2 moves, collision/pickups/death, single world transition. No assumed offsets or raw context memcpy.
3. First shared camera; then audit original camera target, collision, culling and draw-only functions. Separate camera views use each seat's actual player state and native render sandbox without changing canonical gameplay. Confirm both see same world and cinematic/transition handling. Split-screen is later, not required for online independent full-screen views.
4. Only after two actors work locally, set executable-owned netplay profile with fixed identity, shared options and deterministic digest from canonical state, delay-sync first. P1/host owns campaign progression; both run canonical world, no second network state authority. Start with two local native processes and LAN, then Internet ICE/TURN using controlled test lobby. Match content/build/rules, separately prove two physical PCs, input isolation and no divergence across level/boss transitions; implement checkpoint/reconnect only after actual game and snapshot semantics are verified. Enable rollback only after snapshot restore including all host/guest co-op state and deterministic resimulation are certified.

## Reproduction (Windows, developer-only)

PowerShell; use a new directory, never your working installation. Requires Git, Python, CMake, Ninja, compiler and your local original disc/BIOS. This build is not yet a playable download.

```powershell
$Root = Join-Path $HOME "btj-coop-private-probe"
if (Test-Path $Root) { throw "Choose a fresh path; do not overwrite your working installation" }
New-Item -ItemType Directory $Root | Out-Null
Set-Location $Root
git clone --branch native-coop-integration --single-branch https://github.com/ProhorovIlja/Beyond-the-Jungle.git project
git clone --branch v0.1.2 --recurse-submodules https://github.com/alexbeavs-ps1-ports/pitfall-3d-beyond-the-jungle-recomp.git kit
Set-Location kit
if ((git rev-parse HEAD) -ne "83a06efaa803dfcabbfac3c2ff0698998b1504b7") { throw "Unexpected kit revision" }
$FrameworkPatch = (Resolve-Path ..\project\coop\psxrecomp-reserved-actor-input.patch).Path
if ((git -C psxrecomp rev-parse HEAD) -ne "2bd04c41b43ff561c164bbf2810fd2eb58c5f570") { throw "Unexpected framework revision" }
git -C psxrecomp apply --check $FrameworkPatch
if ($LASTEXITCODE) { throw "Framework patch rejected" }
git -C psxrecomp apply $FrameworkPatch
if ($LASTEXITCODE) { throw "Framework patch failed" }
Copy-Item ..\project\coop\btj_native_ingress.c .\btj_native_ingress.c
git apply --check ..\project\coop\psxrecomp-two-seat-probe.patch
if ($LASTEXITCODE) { throw "Patch rejected" }
git apply ..\project\coop\psxrecomp-two-seat-probe.patch
if ($LASTEXITCODE) { throw "Patch failed" }
cmake -S . -B build-probe -G Ninja -DCMAKE_BUILD_TYPE=Release -DPSXRECOMP_FORCE_SETUP_HOST=ON -DRNET_ENABLE_ICE=OFF
if ($LASTEXITCODE) { throw "Configure failed" }
cmake --build build-probe --parallel 4
if ($LASTEXITCODE) { throw "Build failed" }
```

Generate using the disposable setup wizard with a lawful local CUE and BIOS. Keep both new data directories outside the working installation; verify the generated diagnostic build before applying the one-shot read-only probe. Use its actual diagnostic binary with `--debug-port 14370`, `--data-dir` pointing to fresh probe-specific directory and offline mode. The pinned runtime removed pause/continue/step; do not use those commands. In actual Level 01 gameplay use `--history` for one bounded frame-ring observation (temporarily sets and restores four diagnostic regions, not guest state). Example once the private disc path is known:

```powershell
python ..\project\coop\probe_level01_input.py --history --port 14370 --parts "D:\YourPrivateCopy\Pitfall.bin"
```

No raw disc/BIOS or runtime diagnostics with private paths should be committed or shared. Do not launch a public netplay room with this development build.

## Executed on the Dot cloud computer (Linux x64)

- Checked out the exact GitHub branch and upstream pins listed above. GCC 14.2.0, CMake 4.5.2, Ninja, Python 3.12. Ran the unmodified E01–E12 CMake suite with the pinned PSX SDK headers: **17/17 CTest tests passed**, Python unittest discovery **75/75 passed**. These are isolated regression checks, not a game boot.
- Built pinned recomp-net with ICE off; all 130 build steps succeeded. Bounded CTest run: **33/35 passed**, `address_test` failed at live IPv4 size query and `rb_driver_test` exceeded 12 s. A separate actual pair of local UDP processes, upstream `lan_delay_2p`, both exited 0 after 120 admitted ticks; tick lists identical, final_sim=120, both slots supplied 4-byte samples after the two initial neutral startup ticks. No original gameplay state in that example.
- Built same recomp-net with ICE on using the framework's vendored libjuice v1.7.2. Local ICE tests: `host_ice_test`, `ice_rtt_test`, `lobby_ice_launch_test` exited 0; `ice_hub_test` exceeded a 25 s bound after selecting loopback candidates. No WAN/NAT traversal or TURN qualification.
- Applied, reversed, checked and reapplied the title configuration patch to the exact upstream commit; `git diff --check` passed. Actual title CMake configure first stopped at SDL X11/Wayland dependencies. Retried for console-only SDL; CMake selected real recomp-net, retcomm-rbengine, lobby client and `PSX_MAX_PLAYERS=2` but stopped at missing OpenGL development headers/library in recomp-ui. **No generated build, final link, retail game boot or Windows execution.** Existing setup host must not be used as evidence of retail gameplay.
- Input probe Python compilation/help executed, synthetic readback checks passed (byte order and mismatched code anchor rejection). No retail live probe data collected: no private original image or generated native build was available in the attached environment; the connected project original-game/asset folder listings returned no usable image. No assumption that the user's local copies are lost. To progress actor hooks, must obtain access to the authorized local native diagnostic build and original inputs in an isolated workspace.
- No second actor, game camera, collision, death, checkpoint or Internet two-PC session is claimed. No schedules, CI workflows, public lobbies, merges or changes to the working branch/installation.

## Follow-up — original input acquired, native executable linked, main-level port maps (2026-12-31)

The user clarified that original inputs are in the root of their private project Drive folder, not the empty subfolder. Retrieved all three ordered fragments, CUE and SCPH1001 BIOS from that authorized folder. Combined disc SHA256 matched inventory; BIOS matched the kit requirement. Private read-only raw-disc extraction and SHA comparison verified **21/21** executable payloads, including all 11 main levels, boss and shell/movie programs. All originals, generated sources, binaries and captures remain local/private.

### Actual native generation and build

- Resolved the previous Linux CMake OpenGL blocker by downloading the Debian trixie libgl-dev/libglx-dev (1.7.0-3+b1) headers from the [official Debian pool](https://deb.debian.org/debian/pool/main/libg/libglvnd/) and extracting into a private sysroot. No system install. Also extracted companion libegl-dev, libopengl-dev, libglvnd-dev. Used installed libGL.so.1 and libGLX.so.0 for linkage and console-only SDL. Configured successfully with native real recomp-net/retcomm-rbengine and PSX_MAX_PLAYERS=2. Release setup-host build completed.
- The exact kit's `psxrecomp_cli.py generate` actually ran with verified local CUE and SCPH1001, no hash bypass or toolchain download. Output: 403 discovered/generated functions, 402 dispatch entries, eight C shards, 293,161 lines. Generated BIOS backend was already present and used; this stage did not regenerate it. No generated retail code or BIOS is committed.
- Configured a separate Debug build with `-DPSXRECOMP_FORCE_SETUP_HOST=OFF -DPSXRECOMP_REQUIRE_GAME_C=ON -DRNET_ENABLE_ICE=OFF -DSDL_UNIX_CONSOLE_BUILD=ON`, explicit GL include/library paths, `-O0 -g0` for C/C++ and local dependency source cache. **Actual native Linux executable linked**, 40 MiB ELF x86-64, no unresolved shared-library dependencies observed, --help executed. Artifact hash `41525fed32956b2191bf799dc969298f6352cfee8fb6baed65d1219307a9ceb3`. Generated code and retail BIOS not shared.
- Headless software renderer, original config BIOS LLE, two bounded runs saw frames 183/561 and the BIOS exit log indicated no game entry. Diagnostic-only alternate `PSX_BIOS_HLE=1` (still supplied real SCPH1001 and verified disc, not a permanent config change) reached original game entry at frame 107, with PC 0x800819E4 at frame 128. Later GPU capture displayed original copyright/legal text. This is real generated native boot execution plus original disc screen, **not Level 01 gameplay**; no claim of completion, performance, 2-PC online, Windows or a second actor. User separately reports successful solo first-level play on Windows in the existing upstream build. Leave their build/config intact.

### Exact original two-controller path, not a guessed actor

The actual Level 01 original program registers two 34-byte pad buffers (0x8010DDE8 and 0x8010DE0C) at setup address 0x8001E8BC. It reaches the BIOS B0 function 0x12 (InitPAD) via wrapper 0x8005853C and StartPAD (B0 0x13) via 0x8005854C. The decoder at 0x8004E9E4 stores both masks in GP+0x7E0. The complete input path after call 0x800204E8 stores separate held and rising-edge values:
- P1 held GP+0x620, pressed GP+0x704.
- P2 held GP+0x624 (sign-extended high 16 bits), pressed GP+0x708.
- Important: P2 already has **legacy consumers**, so do not simply expose its input as a second actor. Static instruction census of Level 01 shows 179 GP-relative reads of P2 held and 49 of P2 pressed; one cluster at 0x800366AC onwards references vertex editing/debug formatting and changes terrain-related values. Another P2 edge at 0x8002CAE8 changes GP+0x2E0. This needs explicit isolation on the cooperative path; no evidence that those original consumers are a second playable character.

The same masked decoder shape occurs exactly once in each of 11 main-level executables, not in the searched boss/shell/Pit2600 executables. Verified dual buffer setup and full post-edge store sequence for each original level; offsets differ (Level 10 held fields are nonadjacent), so reusing Level 01 offsets globally is unsafe. `native-input-map.json` stores only reviewed derived addresses, GP offsets and payload SHA-256, with no executable bytes. Re-run the exact mapping checks directly against the authorized disc:

```powershell
python .\coop\probe_level01_input.py --verify-map --parts "D:\YourPrivateCopy\Pitfall.bin"
```

Actual run with three original fragments verified **11/11** mappings. The existing diagnostic input script now takes `--level 1..11`, reports both independently held/pressed values, validates the selected retail overlay and checks its code anchors. Optional `--history` uses four existing snapshot regions of the native diagnostic frame ring and restores prior capture settings; mock verified correct same-frame read and restoration. Real gameplay capture is not yet verified (no first-level headless entry). No background poll or guest write.

The Level 01 actor-update candidate begins at 0x8002ACC0 (direct JAL at 0x80021A98), returns at 0x80032EE4; the 57-state native animation dispatch is inside it, not a standalone callable function. Static census of the interval: 8,331 words, 74 unique GP-relative memory offsets (1,401 reads, 665 writes), 136 JAL sites to 14 distinct targets. It includes a pause branch and other shared state. **Never rerun the whole function for P2 without partitioning these effects.** GP+0x7F4 is read as a pointer candidate; no direct GP-relative write found in that executable, so its allocator/ownership remains unknown. Next step is identify actor allocation, pointer/position fields, native collision/render passes, and isolate legacy P2 editor consumers. No guessed actor cloning or game behavior changed.

### Real two-seat network-to-SIO test

`qualify_native_pads.c` is a development qualification fixture, not a network or gameplay module. Uses real pinned recomp-net, actual `psx_pad_apply.c`, production SIO source, and the exact upstream port-poll test helpers (not a mock implementation of console ports). It drives two local UDP processes, varies independent P1/P2 digital button patterns, validates each received packet's tick and active-low mask, then polls actual console controller-bus responses. Both peers exited 0 after 120 ticks with **712 checks per peer, zero failures, 59/60 independent button changes**; the per-tick lists were identical. Repeated with simulated 20 ms receive delay, ±8 ms jitter, 2% packet loss per process and different seeds; both again passed 712 checks, 120 ticks, identical mask sequences. Each peer's simulator reported 144/157 dropped packets; no queue overflow. These numbers characterize this fixture and not performance of the original game. No second-actor gameplay or real WAN claim.

From Linux with paths to pinned framework and previously built recomp-net:
```sh
gcc -std=gnu11 -O2 -DPSX_MAX_PLAYERS=2 \
  -I "$PSX/runtime/include" -I "$PSX/runtime/tests" -I "$PSX/lib/recomp-net/include" \
  coop/qualify_native_pads.c "$PSX/runtime/src/sio.c" "$PSX/runtime/src/psx_pad_apply.c" \
  "$PSX/runtime/tests/merge_link_stubs.c" "$NET_BUILD/librecomp_net.a" -pthread -lm -o /tmp/btj-qualify-pads
timeout 15s /tmp/btj-qualify-pads 0 127.0.0.1:28777 "" > /tmp/btj-p0.txt & host=$!
sleep .2
timeout 15s /tmp/btj-qualify-pads 1 127.0.0.1:0 127.0.0.1:28777 > /tmp/btj-p1.txt & guest=$!
wait "$host"; wait "$guest"
diff -u <(grep '^tick=' /tmp/btj-p0.txt) <(grep '^tick=' /tmp/btj-p1.txt)
```

The test intentionally uses identity port mapping and warmup neutrality; it does not prove all launcher seat/spectator mappings or original-game buffer consumption in live Stage 1. No cosmetics, audio features, CI, scheduling, public lobby or merge added.

## Native actor ingress v2 (2026-12-31)

This is the next direct integration stage, not playable co-op. The two patches are coupled: apply the pinned framework patch first, copy the title-owned C file into the kit, then apply the title configuration patch as shown above. Both patches reverse-check against the actual modified pinned checkouts; source whitespace checks pass. No retail data or generated game code is included.

### Implemented
- Real framework netplay publisher now reserves the canonical admitted port-2 row for the title's actor hook. It validates tick and unique port mapping, fails closed for missing/stale/ambiguous rows, and emits neutral digital and analog values to the original port-2 controller path during cooperative sessions. The original port-1 path is unchanged. Offline control is not reserved. The compile definition is title-scoped.
- Native title-owned compatibility profile `btj-native-coop-ingress-v2` selects delay synchronization only (no rollback or savestates), exactly two seats, and fixed aspect. This is intentionally incompatible with the earlier probe profile. The headless SDL event-pump failure was fixed in the framework patch, allowing real generated game runtime sessions on both peers.
- Level 01 original constructor call at 0x8001F1A8 invokes 0x80053CF8 for the Harry root at 0x8007C8C0. It receives a body-part table at 0x800C6874 and count pointer at 0x8007C2B4. Actual owned HARRY.PFT is 1132 bytes, with 15 unique IDs and 14 child edges; the reviewed allocation instructions require 1424 bytes plus clear-operation headroom. Hooks at that constructor and the candidate actor update 0x8002ACC0 check multiple SHA256 code anchors and GP before reading original state. The online hook observes only; it does not duplicate the original actor, write P1 state or register an actor in the world.
- Explicit disposable offline qualification only: `PSX_GAME_FILTER_OFFLINE_PROBE=1 BTJ_COOP_ALLOCATE_P2=1 BTJ_COOP_INPUT_TRACE=1` attempts the original guest constructor through the native call API using a separate 4 KiB Expansion-1 arena, root, cursor, table and count. It restores the original allocator and stack argument after ordinary return, then checks the 15 unique nodes and separate root. The path refuses online use. An abnormal guest longjmp is a failed disposable test, not a save; do not enable this on the working installation. No world registration, collision or rendering is implemented.

### Executed qualification
- Actual generated Linux Debug native executable linked with the hooks, including the opt-in constructor experiment. Latest private ELF SHA256 (before comment-only edit): 6e59cde63df35d406e01224c3c8801375f867588f4dfc687cea9c6a12973b6a5. This includes the user's private original game material and is not distributed.
- Before headless fix: two native processes aborted at SDL's main-thread assertion. After fix: actual two-peer loopback LAN session using private disc/BIOS and diagnostic HLE boot reached game entry frame 107 on both. At tick 82 both traces showed `original=bfff legacy=ffff actor=bfff available=1`. Extended run rendered legal/loading screens; both peers stopped cleanly, with 48/48 shared canonical digest samples matching through simulation tick 1792. This was real native runtime synchronization, not gameplay or real WAN.
- The developer harness `qualify_ingress_hook.c` compiled the actual hook and verified the locally owned overlay and PFT identities, constructor/update guards, canonical P2 row, three rejected guard cases, original RAM unchanged, isolated constructor-call service contract, one-shot behavior and refusal to allocate online. Guest calls are stubbed in that harness: it does not verify that the original guest constructor successfully executed in the actual game. A separate real offline HLE boot with the experiment enabled reached original menu screens by frame 1797 and exited cleanly after frame 1972; no guarded Level 01 constructor/update trace appeared. This did not prove real guest construction or a second independently moving/rendered Harry. No Windows, second-player camera, collision, bosses, level transitions, checkpoints, public lobby or remote Internet match verified.

### Next gate
Reach Level 01 live in disposable diagnostic execution, obtain the guarded constructor and original actor-update traces, and validate the private original guest constructor against runtime memory and original P1 state. Then isolate per-actor input, movement, animation and collision state before any second update/render pass. Independent cameras and shared world/boss/level state are required before advertising playable multiplayer. Keep solo/co-op saves separate and shared animated menu as possible later work, after in-world co-op is functional. No cosmetics, music changes or automatic runs.

## Live Level 01 actor construction and explicit original pose path (2026-12-31)

The previous stage's open constructor premise is now **verified in the running original game**, rather than a mock. A fresh diagnostic offline HLE boot using the owned retail disc and BIOS reached the real original menu, selected New Game with the PS1 active-low Cross mask, skipped the opening movie, traversed the original Wilderness loading comic and entered Level 01 initialization. At frame ~4210 the actual guarded original constructor emitted:
```text
BTJ_ACTOR_CTOR template=80118000 index=0 child_count=4 table=800c6874 count_ref=8007c2b4 count=0
BTJ_P2_CTOR valid=1 root=9f000080 nodes=15 bytes=1424 charged=0
```
The disposable process exited 0 on the controlled stop. The original guest constructor was genuinely invoked via PSXRecomp's native call API. Its distinct Expansion-1 object and all 15 unique part IDs were checked against the original unchanged player-root slot and independent table. The original P1 constructor ran afterward; this was not registration of P2 in the original world's actor list, rendering, collision or online gameplay. The previous mock-only limitation for construction is resolved; only for the exact Level 01 owned-input identity and explicit offline developer flag.

### Direct pose integration
The native animation routine at 0x80053FB0 accepts an explicit part table, frame descriptor, angle and optional frame origin. Static audit of the actual original overlay: it references GP+0x804 for a read-only movement switch and writes rotation/position fields through the given part-table entries; the called trigonometry helpers do not constitute a duplicate player state machine. The initialization caller 0x8001F5E4 (return 0x8001F5EC) supplies the original Harry part table and zero fourth argument. A later recurring pose call is 0x80032E90; that path is not yet replayed. The new offline-only entry hook checks the exact mapping and instruction hashes, validates descriptor bounds and each part index, then invokes the original pose routine once on the verified independent P2 table and checks that P1 part bytes remain unchanged and whether P2 pose bytes changed. It refuses online calls. This is a real title-integrated native call path, not a stand-alone animation system; it uses the one original frame solely for qualification, not independent input or camera.

The actual updated native Linux executable linked successfully (private ELF SHA256 0d948c72459e7409a802ebab7c9fee2e9a96213d14f270c1052c2103fc4edc19). The developer harness compiled with `-Wall -Wextra -Werror` against the real hook source, PSXRecomp headers and SHA256 implementation. It verified original code anchors and locally owned PFT, the offline-only constructor and pose boundary, distinct table, original RAM unchanged, rejected out-of-range part index, and one-shot behavior. The harness stubs guest calls; it is not evidence of live pose execution.

### Further integration constraints
Original actor update 0x8002ACC0 dispatches 57 animation states (35 unique target addresses); it mixes player state, world, audio/pause and interaction logic. A second whole update remains unsafe. For the game-render path, the P1 recursive object routine call at 0x80021D04 targets 0x80052880: root from GP+0x7F4, matrix at 0x8008C97C, GPU/list-related buffers selected by GP+0x148, extra stack arguments and temporary GP+0x26C. The generic entity routine at 0x80054988 also calls the explicit-table pose routine and then that object routine. These are candidate native integration points; the rendering arena/ordering table, camera and collision contracts still need runtime qualification before duplicating draw calls. For future online construction, use a distinct compatibility ID, deterministic session/level lifecycle and canonical P2 state digest (the framework explicitly supports this); do not use endpoint-local environment flags to enable shared simulation. No cosmetic/audio-player work and no automation.

### Live follow-up after the pose hook was linked
A second independent actual boot of the updated executable reproduced the real P2 constructor success. The scripted controller path reached the original loading comic and New Game path again, emitted the same two constructor lines at approximately frame 4209, then the native process continued until frame 4329 and exited 0 on request. At frame 4329 the original Wilderness loading comic was still displayed. There was **no** `BTJ_P2_POSE` or `BTJ_ACTOR_UPDATE` trace in this bounded run. Thus the original constructor is confirmed twice; the native pose call is compiled and harness-qualified but not yet shown executing in the live game. Next run should continue beyond loading-comic timing until the actual actor update and animation hooks execute, instead of stopping 120 frames after construction.

## Deterministic two-seat actor lifecycle v3 (2026-12-31)

The title profile is now `btj-native-coop-actor-v3`, deliberately incompatible with the earlier ingress-v2 profile. Actual shared simulation changes: both network participants invoke the already twice-validated original Level 01 constructor at the exact guarded constructor edge. In v3 this is not gated by endpoint-local environment variables. Only an ordinary offline diagnostic run requires the explicit previous opt-in; regular offline gameplay remains unchanged.

- The original player root, table, count pointer, return address, GP and code/template SHA identities are all checked. The isolated 4 KiB Expansion-1 arena is session-owned; a later verified construction edge reuses and clears it, increments generation, resets the input descriptor and does not grow the allocator. Calls at the same admitted tick are coalesced. The runtime's session-reset callback clears all native host mirrors. Abnormal guest escape remains a failed experimental execution, not a savestate. The profile still refuses rollback and savestates, uses delay-sync and exactly two seats.
- A title `state_digest` folds explicit canonical generation, constructor status, admitted construction tick, table existence and the 4096 guest bytes into the normal framework digest. Neither clocks nor native host pointers nor local input state are included. Before construction the plugin digest is zero. This is a shared-state diagnostic hash, not authorization or a cryptographic signature.
- At the real guarded P1 actor-update entry, an admitted canonical P2 row is mapped to held and rising-edge positive masks in the independent guest descriptor; the same tick may not advance the prior-input state twice. A consumer must require the descriptor's tick to equal the current admitted tick. These inputs are not written into the original P1 state or the old port-2 debug path, and are not yet translated into character motion. The initial pose experiment remains offline-only pending a successful live pose call. No second update/render, independent camera, collision, death or campaign event registration is enabled.
- The developer harness compiled with strict warnings and verified the previously mapped owned overlay/PFT anchors, offline opt-in, independent allocation and state restoration, repeated construction edge deduplication, later arena reuse, fresh-session reset, input edge/hold/release behavior and changing deterministic digest. Guest calls are mocked there; the native execution qualification is separate. Real updated native Debug Linux executable linked (private build SHA256 6181078f66dea43d367c0234df7783100b13d9673b96470c99add6e3942da408). No generated game code, assets, BIOS, captures or binary is included in GitHub.

For cameras later, the pinned framework has a transaction-scoped `psx_mod_render_local_view` API used by the inspected MegaManX4Recomp example to produce a peer-local image without changing canonical state. The API is a possible native rendering path, not a substitute for tracking two actors, qualifying the original Pitfall draw/camera call graph and preserving the shared world. The current executable recompiles original boot code; dynamic overlays without an available native shard still use the PSXRecomp fallback. Full native overlay coverage is a separate qualification, not implied by the native executable's existence.

For the next native per-actor control pass, a fresh static census of the actual Level 01 update body 0x8002ACC0–0x80032EE4 found 62 distinct directly read GP offsets, 39 directly written offsets, 74 combined, and 136 direct calls to 14 distinct targets. Especially frequent direct stores: GP+0x1D0 (animation state, 118), +0x1CC (animation frame, 117), +0x284 (heading-related state, 129), +0x29C (104), +0x240 (40), +0x2A4 (24), and held/pressed masks +0x620/+0x704 (13 each). These are **not** a complete write set: root-pointer targets, absolute/global stores, and callee side effects also exist. Classify them at the live original update boundary before projecting a second actor context. Do not copy all 74 fields or rerun the state machine blindly, particularly the world/pause/audio paths. The current separate descriptor is the entry point for this work.

Session-owned allocation is an explicit framework build contract, not the default: PSXRecomp otherwise retains guest/GPU arenas across fresh sessions. The title now declares `PSX_MOD_SESSION_RESOURCES ON` on the actual runtime target (documented in pinned PSXRecomp's MOD_PACKAGES.md). This ensures a reset retires the preceding session's guest arena rather than allocating after process-local history. Independently compiled and ran the pinned framework's real `mod_memory_snapshot_test` with its exact build flags; all enhancement snapshot and session allocation checks passed, including refusal inside a render transaction, full session retirement and reuse. A real lobby rematch with actors remains to be qualified.

### Real two-instance Level 01 LAN qualification
Two actual generated native Linux executables, separate private data directories, local UDP loopback, identical owned CUE/BIOS and diagnostic HLE-boot policy. The fresh-session v3 build (ELF 6181078f… above, before the final CMake session-owned flag was added) booted both peers through the actual retail menu, New Game, opening movie and Wilderness loading comic. Both reached original Level 01 constructor around frame 4214; both emitted exactly `valid=1 root=9f000080 nodes=15 bytes=1424 charged=0`. The plugin digest became nonzero and identical at sim 4224 (`808659bc`). Unlike earlier stopped loading runs, this one continued into visible original gameplay and guarded actual actor updates. Both had the same P1 root 0x8017C754 and the same eight initial original player-update samples. The canonical P2 test source varied independent digital directions/face buttons; both copies of the separate P2 input descriptor logged the same 11 state-change samples from sim 4699 through 4891, including positive held/pressed 0x1010 at 4762, 0x1020 at 4780, 0x2040 at 4819 and releases. Two scripted P1 direction presses were also admitted; no P2 movement is implemented.

- 119/119 shared full core digest samples matched through sim 4896, including 22/22 nonzero plugin-state samples after P2 construction; last plugin digest `cbf05bef`. No reported first core/input divergence. Both processes exited 0 at the controlled frame-4898 stop.
- Final native VRAM screenshots were byte-identical (SHA256 2a15183ad32a9e9bd609176e973b9a000e5fbb0b8641d1fe8746e0cb5c46a41a), visibly showing original Level 01 gameplay with the original Harry, **not two rendered characters**. No captures or original content are published.
- Rebuilt the final title with the explicit session-resource contract, all 278 build steps completed; private ELF SHA256 980900f51f20e2a87035f03f6a2a1b2419cc1165d308b275c065d0234820af00. Fresh two-peer startup smoke on this exact final executable reached original game entry frame 107 on each, 9/9 common digests matched to sim 256, exit 0/0. The final session-owned build did not repeat the entire Level 01 run; the full in-level result above is the previous fresh-session v3 build with identical actor source and pre-reset-zero arenas. Real rematch/reload across multiple levels and long gameplay still need testing.
- This is shared native **actor construction and input delivery in the original game**, not a playable two-person Internet co-op. The remaining primary gate is a distinct original actor update/movement/animation/collision path, then drawing the second body and testing independent camera views and shared interactions. No change to protected branches, installed working build, cosmetics, music or schedules.
