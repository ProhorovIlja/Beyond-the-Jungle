# Source from the native recovery build. No network activity occurs here.
btj_network_configure() {
  local mode="${BTJ_NETWORK_MODE:-lan}"
  local expected=OFF
  case "$mode" in
    lan) ;;
    online)
      if [[ "${BTJ_BUILD_MODE:-ordinary}" != native-campaign-probe ]]; then
        echo "Online transport is restricted to the non-fixture native-campaign-probe profile" >&2
        return 2
      fi
      expected=ON
      ;;
    *) echo "Invalid BTJ_NETWORK_MODE (expected lan or online)" >&2; return 2 ;;
  esac
  btj_network_args=("-DRNET_ENABLE_ICE=$expected" "-DBTJ_EXPECT_ICE=$expected"
    -DRNET_ICE_BUNDLE_STATIC=ON -DRNET_ICE_FORCE_TURN=OFF)
  if [[ -n "${BTJ_LIBJUICE_ROOT:-}" ]]; then
    if [[ "$mode" != online ]]; then
      echo "BTJ_LIBJUICE_ROOT requires online mode" >&2
      return 2
    fi
    local juice_root
    juice_root="$(realpath -e -- "$BTJ_LIBJUICE_ROOT")" || return 2
    if [[ ! -f "$juice_root/CMakeLists.txt" || ! -f "$juice_root/include/juice/juice.h" ]]; then
      echo "BTJ_LIBJUICE_ROOT must contain libjuice source" >&2
      return 2
    fi
    btj_network_args+=("-DRNET_LIBJUICE_ROOT=$juice_root")
  fi
}
