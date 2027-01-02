#!/usr/bin/env bash
# Explicit one-shot preparation of pinned upstream (not deployment).
set -Eeuo pipefail
[[ $# == 1 ]] || { echo "Usage: $0 PINNED_RECOMP_NET_SERVER_CHECKOUT" >&2; exit 2; }
src="$(cd "$(dirname "$0")" && pwd)"
server="$(realpath -e "$1")"
[[ "$(git -C "$server" rev-parse HEAD)" == a39d1d448df914602fb00078fb62ce6a42eb0f4f ]]
[[ -z "$(git -C "$server" status --porcelain)" ]]
command -v cargo >/dev/null
git -C "$server" apply --check "$src/recomp-net-server-ready.patch"
git -C "$server" apply "$src/recomp-net-server-ready.patch"
(cd "$server"; cargo test --locked btj_two_seats_must_confirm_every_match)
