#!/usr/bin/env bash
# Explicit one-shot, ROM-free qualification of the pinned upstream netplay library.
set -Eeuo pipefail
umask 077
if [[ $# != 2 ]]; then
  echo "Usage: $0 PINNED_RECOMP_NET_CHECKOUT NEW_BUILD_DIRECTORY" >&2
  exit 2
fi
net="$(realpath -e -- "$1")"
build="$2"
[[ -d "$net" && ! -e "$build" ]] || { echo "Need a checkout and a new build directory" >&2; exit 2; }
pin=7a4d330ecf995b881d167234da3c0b01675fd512
[[ "$(git -C "$net" rev-parse HEAD)" == "$pin" ]] || { echo "Wrong recomp-net revision" >&2; exit 2; }
[[ -z "$(git -C "$net" status --porcelain --untracked-files=normal)" ]] || { echo "Checkout is not clean" >&2; exit 2; }
# The pinned tests are local; no connection to a public lobby is requested.
for cmd in cmake ctest git; do command -v "$cmd" >/dev/null || { echo "Missing tool: $cmd" >&2; exit 2; }; done
source "$(dirname -- "$0")/btj_network_mode.sh"
BTJ_BUILD_MODE=native-campaign-probe BTJ_NETWORK_MODE=online btj_network_configure
args=()
for arg in "${btj_network_args[@]}"; do
  [[ "$arg" == -DBTJ_EXPECT_ICE=* ]] || args+=("$arg")
done
cmake -S "$net" -B "$build" -DRNET_BUILD_TESTS=ON -DRNET_BUILD_EXAMPLES=OFF -DRNET_BUILD_MODULE=OFF "${args[@]}"
tests=(host_ice_test ice_rtt_test lobby_ice_launch_test ice_hub_test)
cmake --build "$build" --parallel "${BTJ_BUILD_JOBS:-4}" --target "${tests[@]}"
# Explicitly run named binaries, including the hub test. Any failure fails the gate.
ctest --test-dir "$build" --no-tests=error --output-on-failure --timeout 180 -R '^(host_ice_test|ice_rtt_test|lobby_ice_launch_test|ice_hub_test)$'
