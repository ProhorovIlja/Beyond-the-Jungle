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

`probe_level01_input.py` reads the original Level 01 overlay directly from locally supplied full BIN/ordered fragments, checks disc and overlay hashes against existing inventory, matches three original instruction ranges to live native RAM, and observes same-frame GP and pad inputs over the **existing** debug port. It has no writes/injections, no background polling, no external connection and exports no original code. Refuses wrong code identity or a changing CPU context. One sample is not a runtime proof of independent actors. Use separate neutral, P1-only, P2-only samples with the diagnostic instance paused in gameplay.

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
git apply --check ..\project\coop\psxrecomp-two-seat-probe.patch
if ($LASTEXITCODE) { throw "Patch rejected" }
git apply ..\project\coop\psxrecomp-two-seat-probe.patch
if ($LASTEXITCODE) { throw "Patch failed" }
cmake -S . -B build-probe -G Ninja -DCMAKE_BUILD_TYPE=Release -DPSXRECOMP_FORCE_SETUP_HOST=ON -DRNET_ENABLE_ICE=OFF
if ($LASTEXITCODE) { throw "Configure failed" }
cmake --build build-probe --parallel 4
if ($LASTEXITCODE) { throw "Build failed" }
```

Generate using the disposable setup wizard with a lawful local CUE and BIOS. Keep both new data directories outside the working installation; verify the generated diagnostic build before applying the one-shot read-only probe. Use its actual diagnostic binary with `--debug-port 14370`, `--data-dir` pointing to fresh probe-specific directory and offline mode. Pause in Level 01 via native diagnostic client (`python psxrecomp/tools/debug_client.py --port 14370 pause`); record separate input observations, resume with `continue`. Example once the private disc path is known:

```powershell
python ..\project\coop\probe_level01_input.py --port 14370 --parts "D:\YourPrivateCopy\Pitfall.bin"
```

No raw disc/BIOS or runtime diagnostics with private paths should be committed or shared. Do not launch a public netplay room with this development build.

## Executed on the Dot cloud computer (Linux x64)

- Checked out the exact GitHub branch and upstream pins listed above. GCC 14.2.0, CMake 4.5.2, Ninja, Python 3.12. Ran the unmodified E01–E12 CMake suite with the pinned PSX SDK headers: **17/17 CTest tests passed**, Python unittest discovery **75/75 passed**. These are isolated regression checks, not a game boot.
- Built pinned recomp-net with ICE off; all 130 build steps succeeded. Bounded CTest run: **33/35 passed**, `address_test` failed at live IPv4 size query and `rb_driver_test` exceeded 12 s. A separate actual pair of local UDP processes, upstream `lan_delay_2p`, both exited 0 after 120 admitted ticks; tick lists identical, final_sim=120, both slots supplied 4-byte samples each tick. No original gameplay state in that example.
- Built same recomp-net with ICE on using the framework's vendored libjuice v1.7.2. Local ICE tests: `host_ice_test`, `ice_rtt_test`, `lobby_ice_launch_test` exited 0; `ice_hub_test` exceeded a 25 s bound after selecting loopback candidates. No WAN/NAT traversal or TURN qualification.
- Applied, reversed, checked and reapplied the title configuration patch to the exact upstream commit; `git diff --check` passed. Actual title CMake configure first stopped at SDL X11/Wayland dependencies. Retried for console-only SDL; CMake selected real recomp-net, retcomm-rbengine, lobby client and `PSX_MAX_PLAYERS=2` but stopped at missing OpenGL development headers/library in recomp-ui. **No generated build, final link, retail game boot or Windows execution.** Existing setup host must not be used as evidence of retail gameplay.
- Input probe Python compilation/help executed, synthetic readback checks passed (byte order and mismatched code anchor rejection). No retail live probe data collected: no private original image or generated native build was available in the attached environment; the connected project original-game/asset folder listings returned no usable image. No assumption that the user's local copies are lost. To progress actor hooks, must obtain access to the authorized local native diagnostic build and original inputs in an isolated workspace.
- No second actor, game camera, collision, death, checkpoint or Internet two-PC session is claimed. No schedules, CI workflows, public lobbies, merges or changes to the working branch/installation.
