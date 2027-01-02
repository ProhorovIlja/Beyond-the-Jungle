#!/usr/bin/env bash
# One-shot developer recovery. Use only a locally authorized retail CUE/BIN and BIOS.
# Never write into a working installation or export original/generated game data.
set -Eeuo pipefail
umask 077
if [[ $# != 3 ]]; then
  printf 'Usage: %s NEW_WORK_ROOT OWNED_CUE OWNED_BIOS\n' "$0" >&2
  exit 2
fi
root="$1"; cue="$(realpath "$2")"; bios="$(realpath "$3")"
[[ -f "$cue" && -f "$bios" ]] || { echo "Owned CUE/BIOS missing" >&2; exit 2; }
[[ ! -e "$root" ]] || { echo "Choose a new private work directory" >&2; exit 2; }
source_dir="$(cd -- "$(dirname -- "$0")" && pwd)"
# Validate the selected transport before creating a work directory or cloning.
source "$source_dir/btj_network_mode.sh"
btj_network_configure
if [[ "${BTJ_BOSS_LIFECYCLE_FIXTURE:-0}" != 0 ]]; then
  [[ "${BTJ_BOSS_LIFECYCLE_FIXTURE}" == 1 && "${BTJ_BUILD_MODE:-ordinary}" == native-campaign-scene-route && "${BTJ_NETWORK_MODE:-lan}" == lan ]] || { echo "Boss lifecycle fixture requires private LAN scene-route QA" >&2; exit 2; }
fi
if [[ "${BTJ_BOSS_SURVIVOR_FIXTURE:-0}" != 0 ]]; then
  [[ "${BTJ_BOSS_SURVIVOR_FIXTURE}" == 1 && "${BTJ_BUILD_MODE:-ordinary}" == native-campaign-boss-valve && "${BTJ_NETWORK_MODE:-lan}" == lan ]] || { echo "Boss survivor fixture requires private LAN boss-valve QA" >&2; exit 2; }
fi
if [[ "${BTJ_SCOURGE_HIT_FIXTURE:-0}" != 0 ]]; then
  [[ "${BTJ_SCOURGE_HIT_FIXTURE}" == 1 && "${BTJ_BUILD_MODE:-ordinary}" == native-campaign-probe && "${BTJ_NETWORK_MODE:-lan}" == lan ]] || { echo "Scourge hit fixture requires private LAN campaign QA" >&2; exit 2; }
fi
if [[ "${BTJ_KRYLL_GUN_FIXTURE:-0}" != 0 ]]; then
  [[ "${BTJ_KRYLL_GUN_FIXTURE}" == 1 && "${BTJ_BUILD_MODE:-ordinary}" == native-campaign-probe && "${BTJ_NETWORK_MODE:-lan}" == lan ]] || { echo "Kryll gun fixture requires private LAN campaign QA" >&2; exit 2; }
fi
if [[ "${BTJ_CHECKPOINT_AUTOSAVE_FIXTURE:-0}" != 0 ]]; then
  [[ "${BTJ_CHECKPOINT_AUTOSAVE_FIXTURE}" == 1 && ( "${BTJ_BUILD_MODE:-ordinary}" == native-campaign-pickup-fixture || "${BTJ_BUILD_MODE:-ordinary}" == native-campaign-exit-fixture ) && "${BTJ_NETWORK_MODE:-lan}" == lan ]] || { echo "Checkpoint autosave fixture requires private LAN pickup/exit QA" >&2; exit 2; }
fi
for cmd in git python cmake ninja cc c++; do command -v "$cmd" >/dev/null || { echo "Missing tool: $cmd" >&2; exit 2; }; done
mkdir -p -- "$root"; root="$(realpath "$root")"
kit="$root/kit"
# Optional public Git object cache from a prior pinned build. It contains
# only the public kit/submodule Git metadata, not generated retail material.
# The exact same revision checks below apply regardless of the path used.
if [[ -n "${BTJ_PUBLIC_GIT_CACHE:-}" ]]; then
  cache="$(realpath -e -- "$BTJ_PUBLIC_GIT_CACHE")"
  [[ -f "$cache/HEAD" && -d "$cache/objects" && -d "$cache/modules" ]]
  mkdir -p -- "$kit"; cp -a -- "$cache" "$kit/.git"
  git -C "$kit" reset --hard 83a06efaa803dfcabbfac3c2ff0698998b1504b7
  git -C "$kit" submodule update --init --no-fetch psxrecomp recomp-ui
  git -C "$kit/psxrecomp" submodule update --init --no-fetch
else
  git clone --depth 1 --branch v0.1.2 https://github.com/alexbeavs-ps1-ports/pitfall-3d-beyond-the-jungle-recomp.git "$kit"
  git -C "$kit" submodule update --init --depth 1 psxrecomp recomp-ui
  git -C "$kit/psxrecomp" submodule update --init --depth 1
fi
[[ "$(git -C "$kit" rev-parse HEAD)" == 83a06efaa803dfcabbfac3c2ff0698998b1504b7 ]]
[[ "$(git -C "$kit/psxrecomp" rev-parse HEAD)" == 2bd04c41b43ff561c164bbf2810fd2eb58c5f570 ]]
[[ "$(git -C "$kit/recomp-ui" rev-parse HEAD)" == 11918821052db9d29f741cddce8f70ac43fe5731 ]]
[[ "$(git -C "$kit/psxrecomp/lib/recomp-net" rev-parse HEAD)" == 7a4d330ecf995b881d167234da3c0b01675fd512 ]]
[[ "$(git -C "$kit/psxrecomp/lib/retcomm-rbengine" rev-parse HEAD)" == 28a2a472986a7d692d0378a22e756b0936413507 ]]
# Correct the pinned ICE candidate filter only for the explicit online profile.
# The pinned transport library, not the title simulation, owns this policy.
if [[ "${BTJ_NETWORK_MODE:-lan}" == online ]]; then
  net="$kit/psxrecomp/lib/recomp-net"
  git -C "$net" apply --check "$source_dir/recomp-net-turn-sdp-filter.patch"
  git -C "$net" apply "$source_dir/recomp-net-turn-sdp-filter.patch"
  git -C "$net" diff --check
  git -C "$kit/psxrecomp" apply --check "$source_dir/psxrecomp-wss-lobby.patch"
  git -C "$kit/psxrecomp" apply "$source_dir/psxrecomp-wss-lobby.patch"
  git -C "$kit/psxrecomp" apply --check "$source_dir/psxrecomp-ice-room-phase.patch"
  git -C "$kit/psxrecomp" apply "$source_dir/psxrecomp-ice-room-phase.patch"
  git -C "$kit/psxrecomp" apply --check "$source_dir/psxrecomp-rematch-ready.patch"
  git -C "$kit/psxrecomp" apply "$source_dir/psxrecomp-rematch-ready.patch"
  cp "$source_dir/btj_wss.c" "$source_dir/btj_wss.h" "$kit/psxrecomp/runtime/src/"
fi
for patch in reserved-actor-input netplay-instruction-hooks netplay-overlay-instructions; do
  git -C "$kit/psxrecomp" apply --check "$source_dir/psxrecomp-$patch.patch"
  git -C "$kit/psxrecomp" apply "$source_dir/psxrecomp-$patch.patch"
done
# Reuse upstream rollback host-timeline and confirmed-execution fixes. The
# pinned title predates these fixes; they apply after reserved input hooks.
for patch in rb-load-restart rb-confirmed-execution rb-omitted-frame rb-movie-gap rb-retained-pin local-view-cpu-vram local-view-gpu-fault; do
  git -C "$kit/psxrecomp" apply --recount --check "$source_dir/psxrecomp-$patch.patch"
  git -C "$kit/psxrecomp" apply --recount "$source_dir/psxrecomp-$patch.patch"
done
for patch in two-seat-probe combat-sites p1-respawn-site enemy-target-sites trap-contact-site fatal-trap-sites remote-region-sites remote-mechanic-sites remote-moving-sites remote-swept-sites dual-swept-site local-view-site; do
  git -C "$kit" apply --check "$source_dir/psxrecomp-$patch.patch"
  git -C "$kit" apply "$source_dir/psxrecomp-$patch.patch"
done
cp "$source_dir/btj_live_fixture.h" "$source_dir/btj_native_actor_factory.h" "$source_dir/btj_native_actor_factory_contract.h" "$source_dir/btj_native_actor_runtime.h" "$source_dir/btj_native_actor_runtime_contract.h" "$source_dir/btj_native_frame_spans_contract.h" "$source_dir/btj_native_respawn_contract.h" "$source_dir/btj_native_actor_bank.h" "$source_dir/btj_native_actor_bank_contract.h" "$source_dir/btj_native_stage_binding.h" "$source_dir/btj_native_stage_binding_contract.h" "$source_dir/btj_native_camera_binding.h" "$source_dir/btj_native_camera_binding_contract.h" "$source_dir/btj_native_camera_audio_contract.h" "$source_dir/btj_native_render_binding.h" "$source_dir/btj_native_render_binding_contract.h" "$source_dir/btj_native_world_binding.h" "$source_dir/btj_native_world_binding_contract.h" "$source_dir/btj_native_pickup_binding.h" "$source_dir/btj_native_pickup_binding_contract.h" "$source_dir/btj_native_heal_binding.h" "$source_dir/btj_native_heal_binding_contract.h" "$source_dir/btj_native_enemy_binding.h" "$source_dir/btj_native_enemy_binding_contract.h" "$source_dir/btj_native_mechanism_binding.h" "$source_dir/btj_native_mechanism_binding_contract.h" "$source_dir/btj_native_action_binding_contract.h" "$source_dir/btj_native_exit_binding_contract.h" "$source_dir/btj_native_result_binding_contract.h" "$source_dir/btj_native_result_autosave_contract.h" "$source_dir/btj_native_boss_factory_contract.h" "$source_dir/btj_native_boss_controller_contract.h" "$source_dir/btj_native_boss_motion_contract.h" "$source_dir/btj_native_boss_camera.h" "$source_dir/btj_native_boss_camera_contract.h" "$source_dir/btj_native_boss_render.h" "$source_dir/btj_native_boss_render_contract.h" "$source_dir/btj_native_boss_lifecycle.h" "$source_dir/btj_native_boss_lifecycle_contract.h" "$source_dir/btj_native_boss_observe.h" "$source_dir/btj_native_boss_motion_probe.h" "$source_dir/btj_native_kryll_gun.h" "$source_dir/btj_native_scourge_hit.h" "$source_dir/btj_native_kryll_contact.h" "$source_dir/btj_native_boss_result_contract.h" "$source_dir/btj_native_boss_shared_gates.h" "$source_dir/btj_native_boss_shared_gates_contract.h" "$source_dir/btj_native_boss_target.h" "$source_dir/btj_native_boss_target_contract.h" "$source_dir/btj_native_boss_aim_contract.h" "$source_dir/btj_native_boss_contact_contract.h" "$source_dir/btj_native_boss_phase.h" "$source_dir/btj_native_password_continue_contract.h" "$source_dir/btj_native_boss_phase_contract.h" "$kit/"
case "${BTJ_BUILD_MODE:-ordinary}" in
  ordinary) cp "$source_dir/btj_native_ingress.c" "$kit/" ;;
  platform-fixture)
    { printf '#define BTJ_COOP_TEST_FIXTURE 1\n#define BTJ_COOP_TEST_VIEW_ONLY 1\n#define BTJ_COOP_TEST_PLATFORM_SUPPORT_ONLY 1\n'; cat "$source_dir/btj_native_ingress.c"; } > "$kit/btj_native_ingress.c"
    ;;
  platform-mode3)
    { printf '#define BTJ_COOP_TEST_FIXTURE 1\n#define BTJ_COOP_TEST_VIEW_ONLY 1\n#define BTJ_COOP_TEST_PLATFORM_SUPPORT_ONLY 1\n#define BTJ_COOP_TEST_PLATFORM_MODE3_ONLY 1\n'; cat "$source_dir/btj_native_ingress.c"; } > "$kit/btj_native_ingress.c"
    ;;
  platform-mode5)
    { printf '#define BTJ_COOP_TEST_FIXTURE 1\n#define BTJ_COOP_TEST_VIEW_ONLY 1\n#define BTJ_COOP_TEST_PLATFORM_SUPPORT_ONLY 1\n#define BTJ_COOP_TEST_PLATFORM_MODE5_ONLY 1\n'; cat "$source_dir/btj_native_ingress.c"; } > "$kit/btj_native_ingress.c"
    ;;
  platform-jump)
    { printf '#define BTJ_COOP_TEST_FIXTURE 1\n#define BTJ_COOP_TEST_VIEW_ONLY 1\n#define BTJ_COOP_TEST_PLATFORM_SUPPORT_ONLY 1\n#define BTJ_COOP_TEST_PLATFORM_JUMP_ONLY 1\n'; cat "$source_dir/btj_native_ingress.c"; } > "$kit/btj_native_ingress.c"
    ;;
  platform-depart)
    { printf '#define BTJ_COOP_TEST_FIXTURE 1\n#define BTJ_COOP_TEST_VIEW_ONLY 1\n#define BTJ_COOP_TEST_PLATFORM_SUPPORT_ONLY 1\n#define BTJ_COOP_TEST_PLATFORM_JUMP_ONLY 1\n#define BTJ_COOP_TEST_PLATFORM_DEPART_ONLY 1\n'; cat "$source_dir/btj_native_ingress.c"; } > "$kit/btj_native_ingress.c"
    ;;
  platform-walk)
    { printf '#define BTJ_COOP_TEST_FIXTURE 1\n#define BTJ_COOP_TEST_VIEW_ONLY 1\n#define BTJ_COOP_TEST_PLATFORM_SUPPORT_ONLY 1\n#define BTJ_COOP_TEST_PLATFORM_JUMP_ONLY 1\n#define BTJ_COOP_TEST_PLATFORM_DEPART_ONLY 1\n#define BTJ_COOP_TEST_PLATFORM_WALK_ONLY 1\n'; cat "$source_dir/btj_native_ingress.c"; } > "$kit/btj_native_ingress.c"
    ;;
  native-integrated)
    { printf '#define BTJ_COOP_NATIVE_INTEGRATED 1\n'; cat "$source_dir/btj_native_ingress.c"; } > "$kit/btj_native_ingress.c"
    cp "$source_dir/btj_native_context_probe.h" "$source_dir/btj_native_pickup_probe.h" "$source_dir/btj_native_checkpoint_probe.h" "$source_dir/btj_native_effects.h" "$kit/"
    python "$source_dir/enable_native_pickup_sites.py" "$kit/game.toml"
    python "$source_dir/enable_native_world_sites.py" "$kit/game.toml"
    ;;
  native-integrated-snapshot|native-integrated-recovery|native-campaign-probe|native-campaign-scene-route|native-campaign-rollback|native-campaign-pickup-fixture|native-campaign-heal-fixture|native-campaign-enemy-fixture|native-campaign-enemy-attack-fixture|native-campaign-mechanism-fixture|native-campaign-overlap-fixture|native-campaign-action-fixture|native-campaign-dual-action-fixture|native-campaign-exit-fixture|native-campaign-boss-handoff|native-campaign-boss-motion|native-campaign-boss-valve)
    { if [[ "${BTJ_BUILD_MODE}" == native-campaign-probe || "${BTJ_BUILD_MODE}" == native-campaign-scene-route || "${BTJ_BUILD_MODE}" == native-campaign-rollback || "${BTJ_BUILD_MODE}" == native-campaign-pickup-fixture || "${BTJ_BUILD_MODE}" == native-campaign-heal-fixture || "${BTJ_BUILD_MODE}" == native-campaign-enemy-fixture || "${BTJ_BUILD_MODE}" == native-campaign-enemy-attack-fixture || "${BTJ_BUILD_MODE}" == native-campaign-mechanism-fixture || "${BTJ_BUILD_MODE}" == native-campaign-overlap-fixture || "${BTJ_BUILD_MODE}" == native-campaign-action-fixture || "${BTJ_BUILD_MODE}" == native-campaign-dual-action-fixture || "${BTJ_BUILD_MODE}" == native-campaign-exit-fixture || "${BTJ_BUILD_MODE}" == native-campaign-boss-handoff || "${BTJ_BUILD_MODE}" == native-campaign-boss-motion || "${BTJ_BUILD_MODE}" == native-campaign-boss-valve ]]; then printf '#define BTJ_COOP_EXPERIMENTAL_CAMPAIGN 1\n'; fi; if [[ "${BTJ_BUILD_MODE}" == native-campaign-scene-route ]]; then printf '#define BTJ_COOP_TEST_SCENE_ROUTE 1\n#define BTJ_COOP_TEST_BOSS_HANDOFF 1\n#define BTJ_COOP_TEST_BOSS_MOTION 1\n#define BTJ_COOP_TEST_BOSS_ALL_MOTION 1\n#define BTJ_COOP_TEST_RENDER09_DIAG 1\n'; if [[ "${BTJ_BOSS_LIFECYCLE_FIXTURE:-0}" == 1 ]]; then printf '#define BTJ_COOP_EXPERIMENTAL_BOSS_LIFECYCLE 1\n#define BTJ_COOP_TEST_BOSS_LIFECYCLE_FIXTURE 1\n'; fi; fi; if [[ "${BTJ_BUILD_MODE}" == native-campaign-probe ]]; then printf '#define BTJ_COOP_CAMPAIGN_UNIFIED 1\n#define BTJ_COOP_TEST_BOSS_HANDOFF 1\n#define BTJ_COOP_TEST_BOSS_MOTION 1\n#define BTJ_COOP_TEST_BOSS_ALL_MOTION 1\n#define BTJ_COOP_EXPERIMENTAL_BOSS_LIFECYCLE 1\n#define BTJ_COOP_CHECKPOINT_AUTOSAVE 1\n'; fi; if [[ "${BTJ_BUILD_MODE}" == native-campaign-rollback ]]; then printf '#define BTJ_COOP_TEST_ROLLBACK 1\n'; fi; if [[ "${BTJ_BUILD_MODE}" == native-integrated-recovery || "${BTJ_BUILD_MODE}" == native-campaign-probe || "${BTJ_BUILD_MODE}" == native-campaign-scene-route || "${BTJ_BUILD_MODE}" == native-campaign-rollback || "${BTJ_BUILD_MODE}" == native-campaign-pickup-fixture || "${BTJ_BUILD_MODE}" == native-campaign-heal-fixture || "${BTJ_BUILD_MODE}" == native-campaign-enemy-fixture || "${BTJ_BUILD_MODE}" == native-campaign-enemy-attack-fixture || "${BTJ_BUILD_MODE}" == native-campaign-mechanism-fixture || "${BTJ_BUILD_MODE}" == native-campaign-overlap-fixture || "${BTJ_BUILD_MODE}" == native-campaign-action-fixture || "${BTJ_BUILD_MODE}" == native-campaign-dual-action-fixture || "${BTJ_BUILD_MODE}" == native-campaign-exit-fixture || "${BTJ_BUILD_MODE}" == native-campaign-boss-handoff || "${BTJ_BUILD_MODE}" == native-campaign-boss-motion || "${BTJ_BUILD_MODE}" == native-campaign-boss-valve ]]; then printf '#define BTJ_COOP_EXPERIMENTAL_RECOVERY 1\n'; fi; if [[ "${BTJ_BUILD_MODE}" == native-campaign-pickup-fixture || "${BTJ_BUILD_MODE}" == native-campaign-heal-fixture ]]; then printf '#define BTJ_COOP_TEST_CAMPAIGN_PICKUP_ROUTE 1\n'; fi; if [[ "${BTJ_BUILD_MODE}" == native-campaign-heal-fixture ]]; then printf '#define BTJ_COOP_TEST_CAMPAIGN_HEAL_ROUTE 1\n'; fi; if [[ "${BTJ_CHECKPOINT_AUTOSAVE_FIXTURE:-0}" == 1 ]]; then printf '#define BTJ_COOP_CHECKPOINT_AUTOSAVE 1\n'; fi; if [[ "${BTJ_BUILD_MODE}" == native-campaign-enemy-fixture || "${BTJ_BUILD_MODE}" == native-campaign-enemy-attack-fixture ]]; then printf '#define BTJ_COOP_TEST_CAMPAIGN_ENEMY_ROUTE 1\n'; fi; if [[ "${BTJ_BUILD_MODE}" == native-campaign-enemy-attack-fixture ]]; then printf '#define BTJ_COOP_TEST_CAMPAIGN_ENEMY_ATTACK_ROUTE 1\n'; fi; if [[ "${BTJ_BUILD_MODE}" == native-campaign-mechanism-fixture ]]; then printf '#define BTJ_COOP_TEST_CAMPAIGN_MECHANISM_ROUTE 1\n'; fi; if [[ "${BTJ_BUILD_MODE}" == native-campaign-overlap-fixture ]]; then printf '#define BTJ_COOP_TEST_CAMPAIGN_OVERLAP_ROUTE 1\n'; fi; if [[ "${BTJ_BUILD_MODE}" == native-campaign-action-fixture || "${BTJ_BUILD_MODE}" == native-campaign-dual-action-fixture ]]; then printf '#define BTJ_COOP_TEST_CAMPAIGN_ACTION_ROUTE 1\n'; fi; if [[ "${BTJ_BUILD_MODE}" == native-campaign-dual-action-fixture ]]; then printf '#define BTJ_COOP_TEST_CAMPAIGN_DUAL_ACTION_ROUTE 1\n'; fi; if [[ "${BTJ_BUILD_MODE}" == native-campaign-exit-fixture || "${BTJ_BUILD_MODE}" == native-campaign-boss-handoff || "${BTJ_BUILD_MODE}" == native-campaign-boss-motion || "${BTJ_BUILD_MODE}" == native-campaign-boss-valve ]]; then printf '#define BTJ_COOP_TEST_CAMPAIGN_EXIT_ROUTE 1\n'; fi; if [[ "${BTJ_BUILD_MODE}" == native-campaign-boss-handoff || "${BTJ_BUILD_MODE}" == native-campaign-boss-motion || "${BTJ_BUILD_MODE}" == native-campaign-boss-valve ]]; then printf '#define BTJ_COOP_TEST_BOSS_HANDOFF 1\n'; fi; if [[ "${BTJ_BUILD_MODE}" == native-campaign-boss-motion || "${BTJ_BUILD_MODE}" == native-campaign-boss-valve ]]; then printf '#define BTJ_COOP_TEST_BOSS_MOTION 1\n'; fi; if [[ "${BTJ_BUILD_MODE}" == native-campaign-boss-valve ]]; then printf '#define BTJ_COOP_TEST_BOSS_VALVE 1\n'; fi; if [[ "${BTJ_BOSS_SURVIVOR_FIXTURE:-0}" == 1 ]]; then printf '#define BTJ_COOP_EXPERIMENTAL_BOSS_LIFECYCLE 1\n#define BTJ_COOP_TEST_BOSS_LIFECYCLE_FIXTURE 1\n#define BTJ_COOP_TEST_BOSS_SURVIVOR_FIXTURE 1\n'; fi; if [[ "${BTJ_SCOURGE_HIT_FIXTURE:-0}" == 1 ]]; then printf '#define BTJ_COOP_TEST_SCOURGE_HIT_FIXTURE 1\n'; fi; if [[ "${BTJ_KRYLL_GUN_FIXTURE:-0}" == 1 ]]; then printf '#define BTJ_COOP_TEST_KRYLL_GUN_FIXTURE 1\n'; fi; printf '#define BTJ_COOP_NATIVE_INTEGRATED 1\n#define BTJ_COOP_EXPERIMENTAL_SNAPSHOT_PROVIDER 1\n'; cat "$source_dir/btj_native_ingress.c"; } > "$kit/btj_native_ingress.c"
    cp "$source_dir/btj_native_context_probe.h" "$source_dir/btj_native_pickup_probe.h" "$source_dir/btj_native_checkpoint_probe.h" "$source_dir/btj_native_effects.h" "$source_dir/btj_native_snapshot.h" "$source_dir/btj_native_snapshot_reserve.h" "$kit/"
    python "$source_dir/enable_native_pickup_sites.py" "$kit/game.toml"
    python "$source_dir/enable_native_world_sites.py" "$kit/game.toml"
    if [[ "${BTJ_BUILD_MODE}" == native-campaign-probe || "${BTJ_BUILD_MODE}" == native-campaign-scene-route || "${BTJ_BUILD_MODE}" == native-campaign-rollback || "${BTJ_BUILD_MODE}" == native-campaign-pickup-fixture || "${BTJ_BUILD_MODE}" == native-campaign-heal-fixture || "${BTJ_BUILD_MODE}" == native-campaign-enemy-fixture || "${BTJ_BUILD_MODE}" == native-campaign-enemy-attack-fixture || "${BTJ_BUILD_MODE}" == native-campaign-mechanism-fixture || "${BTJ_BUILD_MODE}" == native-campaign-overlap-fixture || "${BTJ_BUILD_MODE}" == native-campaign-action-fixture || "${BTJ_BUILD_MODE}" == native-campaign-dual-action-fixture || "${BTJ_BUILD_MODE}" == native-campaign-exit-fixture || "${BTJ_BUILD_MODE}" == native-campaign-boss-handoff || "${BTJ_BUILD_MODE}" == native-campaign-boss-motion || "${BTJ_BUILD_MODE}" == native-campaign-boss-valve ]]; then if [[ "${BTJ_BUILD_MODE}" == native-campaign-scene-route ]]; then python "$source_dir/enable_native_campaign_sites.py" "$kit/game.toml" --boss-handoff --scene-route; elif [[ "${BTJ_BUILD_MODE}" == native-campaign-probe || "${BTJ_BUILD_MODE}" == native-campaign-boss-handoff || "${BTJ_BUILD_MODE}" == native-campaign-boss-motion || "${BTJ_BUILD_MODE}" == native-campaign-boss-valve ]]; then python "$source_dir/enable_native_campaign_sites.py" "$kit/game.toml" --boss-handoff; else python "$source_dir/enable_native_campaign_sites.py" "$kit/game.toml"; fi; fi
    ;;
  native-world)
    { printf '#define BTJ_COOP_TEST_FIXTURE 1\n#define BTJ_COOP_TEST_NATIVE_CONTEXT_ONLY 1\n#define BTJ_COOP_TEST_NATIVE_PERSISTENT_ONLY 1\n#define BTJ_COOP_TEST_NATIVE_PICKUP_ONLY 1\n#define BTJ_COOP_TEST_NATIVE_BATCH_ONLY 1\n#define BTJ_COOP_TEST_NATIVE_WORLD_ONLY 1\n'; cat "$source_dir/btj_native_ingress.c"; } > "$kit/btj_native_ingress.c"
    cp "$source_dir/btj_native_context_probe.h" "$source_dir/btj_native_pickup_probe.h" "$source_dir/btj_native_checkpoint_probe.h" "$kit/"
    python "$source_dir/enable_native_pickup_sites.py" "$kit/game.toml"
    python "$source_dir/enable_native_world_sites.py" "$kit/game.toml"
    ;;
  native-batch)
    { printf '#define BTJ_COOP_TEST_FIXTURE 1\n#define BTJ_COOP_TEST_NATIVE_CONTEXT_ONLY 1\n#define BTJ_COOP_TEST_NATIVE_PERSISTENT_ONLY 1\n#define BTJ_COOP_TEST_NATIVE_PICKUP_ONLY 1\n#define BTJ_COOP_TEST_NATIVE_BATCH_ONLY 1\n'; cat "$source_dir/btj_native_ingress.c"; } > "$kit/btj_native_ingress.c"
    cp "$source_dir/btj_native_context_probe.h" "$source_dir/btj_native_pickup_probe.h" "$kit/"
    python "$source_dir/enable_native_pickup_sites.py" "$kit/game.toml"
    ;;
  native-pickup)
    { printf '#define BTJ_COOP_TEST_FIXTURE 1\n#define BTJ_COOP_TEST_NATIVE_CONTEXT_ONLY 1\n#define BTJ_COOP_TEST_NATIVE_PERSISTENT_ONLY 1\n#define BTJ_COOP_TEST_NATIVE_PICKUP_ONLY 1\n'; cat "$source_dir/btj_native_ingress.c"; } > "$kit/btj_native_ingress.c"
    cp "$source_dir/btj_native_context_probe.h" "$source_dir/btj_native_pickup_probe.h" "$kit/"
    python "$source_dir/enable_native_pickup_sites.py" "$kit/game.toml"
    ;;
  native-persistent)
    { printf '#define BTJ_COOP_TEST_FIXTURE 1\n#define BTJ_COOP_TEST_NATIVE_CONTEXT_ONLY 1\n#define BTJ_COOP_TEST_NATIVE_PERSISTENT_ONLY 1\n'; cat "$source_dir/btj_native_ingress.c"; } > "$kit/btj_native_ingress.c"
    cp "$source_dir/btj_native_context_probe.h" "$kit/"
    ;;
  native-context)
    { printf '#define BTJ_COOP_TEST_FIXTURE 1\n#define BTJ_COOP_TEST_NATIVE_CONTEXT_ONLY 1\n'; cat "$source_dir/btj_native_ingress.c"; } > "$kit/btj_native_ingress.c"
    cp "$source_dir/btj_native_context_probe.h" "$kit/"
    ;;
  *) echo "Invalid BTJ_BUILD_MODE" >&2; exit 2 ;;
esac
# Wire phase epoch is incompatible with clients from the old experimental profile.
if [[ "${BTJ_NETWORK_MODE:-lan}" == online ]]; then
  python "$source_dir/btj_online_identity.py" "$kit/btj_native_ingress.c"
fi
git -C "$kit" diff --check
git -C "$kit/psxrecomp" diff --check
# The original project generator enforces its known retail identities.
(cd "$kit"; python psxrecomp/psxrecomp_cli.py generate --project-root "$kit" --config "$kit/game.toml" --disc "$cue" --bios "$bios" --no-toolchain-download) > "$root/generate.log" 2>&1
cp "$source_dir/btj_network.cmake" "$source_dir/btj_network_capability.c" "$kit/"
printf '\ninclude("${CMAKE_CURRENT_SOURCE_DIR}/btj_network.cmake")\n' >> "$kit/CMakeLists.txt"
args=(-S "$kit" -B "$root/build" -G Ninja -DCMAKE_BUILD_TYPE=Debug '-DCMAKE_C_FLAGS_DEBUG=-O0 -g0' '-DCMAKE_CXX_FLAGS_DEBUG=-O0 -g0'
  -DPSXRECOMP_FORCE_SETUP_HOST=OFF -DPSXRECOMP_REQUIRE_GAME_C=ON -DSDL_UNIX_CONSOLE_BUILD=ON "${btj_network_args[@]}")
# Optional private Debian GL headers; no system package installation.
if [[ -n "${BTJ_GL_SYSROOT:-}" ]]; then
  inc="$(realpath "$BTJ_GL_SYSROOT")/usr/include"
  [[ -f "$inc/GL/gl.h" && -f "$inc/EGL/egl.h" ]]
  gl_lib="${BTJ_GL_LIBDIR:-/usr/lib/x86_64-linux-gnu}"
  args+=("-DCMAKE_C_FLAGS=-I$inc" "-DCMAKE_CXX_FLAGS=-I$inc" "-DOPENGL_INCLUDE_DIR=$inc"
    "-DOPENGL_gl_LIBRARY=$gl_lib/libGL.so.1" "-DOPENGL_glx_LIBRARY=$gl_lib/libGLX.so.0"
    "-DOPENGL_egl_LIBRARY=$gl_lib/libEGL.so.1" "-DOPENGL_opengl_LIBRARY=$gl_lib/libOpenGL.so.0")
fi
cmake "${args[@]}" > "$root/configure.log" 2>&1
cmake --build "$root/build" --parallel "${BTJ_BUILD_JOBS:-4}" > "$root/build.log" 2>&1
"$root/build/btj_network_capability" > "$root/network-capability.json"
cat "$root/network-capability.json"
sha256sum "$root/build/pitfall_3d_beyond_the_jungle"
echo "Private native build complete. A linked executable is not gameplay qualification."
