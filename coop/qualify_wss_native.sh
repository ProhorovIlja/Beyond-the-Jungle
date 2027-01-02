#!/usr/bin/env bash
# One-shot proof against the exact runtime and already compiled pinned libraries.
set -Eeuo pipefail
[[ $# == 4 || $# == 6 ]] || { echo "Usage: $0 PINNED_PSXRECOMP PINNED_NET_INCLUDE ICE_ARCHIVE JUICE_ARCHIVE [JUICE_INCLUDE JUICE_SERVER_ARCHIVE]" >&2; exit 2; }
src="$(cd "$(dirname "$0")" && pwd)"
psx="$(realpath -e "$1")"; net="$(realpath -e "$2")"
ice="$(realpath -e "$3")"; juice="$(realpath -e "$4")"
[[ "$(git -C "$psx" rev-parse HEAD)" == 2bd04c41b43ff561c164bbf2810fd2eb58c5f570 ]]
tmp="$(mktemp -d)"; trap 'rm -rf -- "$tmp"' EXIT
mkdir -p "$tmp/runtime/src" "$tmp/runtime/include"
for f in runtime/src/psx_lobby_client.c runtime/runtime.cmake runtime/include/psx_lobby_client.h runtime/include/mod_netplay.h runtime/include/psx_lobby_launch_transport.h runtime/include/netplay_bios_settle.h runtime/include/host_time.h runtime/include/psx_bios_known_images.h runtime/src/host_time.c runtime/src/netplay_bios_settle.c; do
    git -C "$psx" show "HEAD:$f" > "$tmp/$f"
done
(cd "$tmp"
for patch in psxrecomp-wss-lobby psxrecomp-ice-room-phase psxrecomp-rematch-ready psxrecomp-rejoin-epoch; do
    git apply --check "$src/$patch.patch"
    git apply "$src/$patch.patch"
done)
read -r -a curl_flags <<< "$(pkg-config --cflags --libs libcurl)"
cc -std=gnu11 -DPSX_HAS_LOBBY_CLIENT=1 '-DPSX_GAME_VERSION="test"' -DRNET_ENABLE_ICE=1 \
    -I"$src" -I"$tmp/runtime/include" -I"$net" -I"$net/recomp_net" \
    "$src/tests/test_wss_lobby.c" "$src/btj_wss.c" \
    "$tmp/runtime/src/psx_lobby_client.c" "$tmp/runtime/src/netplay_bios_settle.c" "$tmp/runtime/src/host_time.c" \
    "$ice" "$juice" "${curl_flags[@]}" -pthread -lm -o "$tmp/lobby"
python "$src/qualify_wss.py" "$tmp/lobby"

if [[ $# == 6 ]]; then
    juice_include="$(realpath -e "$5")"
    juice_server="$(realpath -e "$6")"
    cc -std=gnu11 -DPSX_HAS_LOBBY_CLIENT=1 '-DPSX_GAME_VERSION="test"' -DRNET_ENABLE_ICE=1 \
        -I"$src" -I"$tmp/runtime/include" -I"$net" -I"$net/recomp_net" -I"$net/../src" \
        "$src/tests/btj_wss_session.c" "$src/btj_wss.c" \
        "$tmp/runtime/src/psx_lobby_client.c" "$tmp/runtime/src/netplay_bios_settle.c" "$tmp/runtime/src/host_time.c" \
        "$ice" "$juice" "${curl_flags[@]}" -pthread -lm -Wl,--wrap=sendto -o "$tmp/session"
    cc -std=gnu11 -I"$juice_include" "$src/tests/btj_turn_fixture.c" "$juice_server" -pthread -lm -o "$tmp/turn"
    python "$src/qualify_wss_session.py" "$tmp/session" "$tmp/turn"
fi
