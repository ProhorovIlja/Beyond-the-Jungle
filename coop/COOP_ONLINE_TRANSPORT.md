# Internet transport integration — v69 companion

## Problem and change

The existing recovery builder unconditionally supplied `-DRNET_ENABLE_ICE=OFF`.
Its title patch also deliberately defaults the lobby endpoint to loopback.
Direct IP / LAN and existing development runs must not regress. The native
runtime already has a WebSocket lobby client, host relay over ICE, optional
TURN configuration, and SFU fallback; no replacement protocol is added.

- Default `BTJ_NETWORK_MODE=lan`: retains the previous ICE-off configuration.
- Explicit `BTJ_NETWORK_MODE=online BTJ_BUILD_MODE=native-campaign-probe`:
  selects existing upstream ICE support, static libjuice, and normal candidate
  selection (not forced TURN). No experimental fixture profiles are enabled.
- `BTJ_LIBJUICE_ROOT=/path/to/local/juice` is optional for offline configure.
  It is an explicit trusted source override, not authenticated by this wrapper;
  normally the pinned upstream recipe downloads v1.7.2 with SHA256
  `75159867c4a5a689a6559e11aa0d30c9eba12ce73a4ae3d898b521467e1f635d`.
  Upstream may prefer an already-vendored source tree. No library is bundled here.
- The build links and executes `btj_network_capability` against the same
  `recomp_net` CMake target as the runtime and emits
  `network-capability.json`. Build fails if expected and actual capability
  disagree. This checks link/feature state, not WAN gameplay.
- Keep the existing loopback default. For an explicitly selected authorized
  lobby, the unmodified runtime reads `PSX_NET_LOBBY_URL`. No external endpoint
  is deployed or contacted by these changes. Use compatible versions, discs,
  configuration and save profiles on both peers. Runtime's existing networking
  settings choose host relay/ICE and Force TURN when needed; no credentials
  or public server dependency is embedded.

Example (developer, private owned inputs):

```bash
BTJ_NETWORK_MODE=online BTJ_BUILD_MODE=native-campaign-probe \
  bash coop/recover_native_linux.sh /private/new-online-build /private/game.cue /private/bios.bin
```

The existing native-campaign-probe remains experimental, not a release.
The same game menu/lobby and runtime APIs must be used for online tests;
a capability probe alone is not a successful connection. An explicitly
configured compatible signaling server, NAT traversal and platform testing
are still necessary.

## One-shot upstream qualification

```bash
bash coop/qualify_native_transport.sh /private/pinned/recomp-net /private/new-net-build
```

Requires an unmodified exact pinned checkout and working CMake/CTest (3.17+
for --no-tests=error). It builds and runs the existing four upstream ICE
tests; no retail data is read. No timers, services, continuous checks or
scheduled tasks are installed.

## Actual verification, 2027-01-02

Base title branch: `8ba6070966c575f03e51b1d958ab28f5514afd82`.
Retrieved source/header files from GitHub pinned trees and matched each blob
against its Git SHA-1: 129 files (84 recomp-net including the .inc, 45 libjuice).
Using GCC 14.2.0, directly compiled the stock C source trees as static
libraries with the relevant pinned CMake flags for Linux, separately with
ICE enabled and disabled. No test stub replaced any network implementation.
CMake and Ninja are absent in this workspace; the title CMake integration
and standalone CMake wrapper have not been executed here.

| Check | Result |
|---|---|
| Shell mode contract | 7/7 |
| Real linked capability: matching ON and OFF | 2/2 exit 0 |
| Real linked capability: deliberately mismatched ON and OFF | 2/2 rejected (exit 1) |
| Upstream host_ice_test | exit 0, 51 PASS |
| Upstream ice_rtt_test | exit 0, 5 PASS |
| Upstream lobby_ice_launch_test | exit 0, 17 PASS |
| Upstream ice_hub_test | exit 0, 20 PASS |

The hub test explicitly skipped the delivery check in its silent-seat case
because sessions could not reach RUNNING; its ICE-state assertions passed.
The other hub/adoption/delivery tests exercised real loopback UDP.
Upstream lobby launch test refuses a missing guest rather than silently
launching a smaller game. These are localhost tests; public WAN, real
STUN/TURN traversal, Windows title linking, actual campaign play, hard
disconnect/rejoin, and production lobby operation remain unqualified.

## Source references (exact revisions)

- [PSXRecomp netplay documentation](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/docs/NETPLAY.md)
- [Existing lobby endpoint and ICE preference](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/src/psx_lobby_client.c)
- [recomp-net configuration](https://github.com/RetroPortingToolKit/recomp-net/blob/7a4d330ecf995b881d167234da3c0b01675fd512/CMakeLists.txt)
- [recomp-net original tests](https://github.com/RetroPortingToolKit/recomp-net/tree/7a4d330ecf995b881d167234da3c0b01675fd512/tests)
- [libjuice v1.7.2](https://github.com/paullouisageneau/libjuice/tree/3c40a3545b6b1b62c7adee7f8f2bd58aa290afd6)

No proprietary game content, third-party source trees, generated retail code
or binaries are included. Separate companion branch only; Ember's gameplay
branch is unchanged.

## Follow-up: real TURN transport and SDP correction

See [COOP_TURN_QUALIFICATION.md](COOP_TURN_QUALIFICATION.md) for the online-only
candidate filter patch and actual 2P direct/forced TURN/auto ICE input +
STATE test. The audited newer server explicitly retired SFU; the runtime's
legacy SFU support is not proof of a server offering it. The inspected server
has a 2P ICE fallback, which is not yet live-server-qualified; pinned runtime
does not support WSS.

## Follow-up: TLS WebSocket signaling

The pinned WSS limitation described above is addressed in the online-only
companion patch. See [COOP_WSS_QUALIFICATION.md](COOP_WSS_QUALIFICATION.md).
The underlying game simulation and lobby semantics are unchanged.
