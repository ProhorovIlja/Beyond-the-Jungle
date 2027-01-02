# Secure online signaling — v69 companion

## Reuse and scope

The pinned PSXRecomp runtime (2bd04c41b43ff561c164bbf2810fd2eb58c5f570)
explicitly rejects wss and implements a raw HTTP/WebSocket upgrade itself.
The online-only recovery patch now delegates WSS/TLS and WebSocket framing
to libcurl (8.14 minimum with TLS and wss enabled). Use a currently supported,
security-patched build of libcurl for release. No change to room JSON, ICE,
TURN, game simulation, stock menu or assets. LAN mode is not patched and
does not acquire a curl dependency.

- Existing asynchronous connect worker, main pump and runtime APIs reused.
- Mandatory CA and hostname verification, TLS 1.2+, no redirects or proxy,
  no plaintext fallback; online profile permits plain ws only to IPv4
  loopback for the existing private developer server.
- Optional BTJ_WSS_CA_FILE points at a trusted private CA file; it never
  disables TLS verification. The system/libcurl CA backend is used otherwise.
- bounded FIFO, nonblocking send/receive, fragmented text, control frames
  delegated to libcurl, fail closed on invalid/oversized frames or queue
  overload. Existing application layer is still responsible for valid JSON.
- Atomics replace racy volatile connect-worker flags. Existing cancel/reap
  generation semantics kept. The WSS worker reads its own immutable URL
  and transfers the curl handle to the main pump only after completion.
- Explicit CMake CURL::libcurl dependency in online runtime; linked feature
  gate checks ICE and WSS at build completion. No external server hardcoded.
- To use an authorized TLS-enabled compatible lobby, set
  PSX_NET_LOBBY_URL=wss://your-authorized-host/path. The path and endpoint
  must match the service; no external service was deployed or contacted.

## Qualification

Exact PSXRecomp blob hashes verified from GitHub before compiling the
patched original client, pinned netplay BIOS settlement and host time.
GCC 14.2, actual libcurl 8.14.1/OpenSSL, existing pinned recomp-net and
libjuice archives (ICE+fixed filter), Linux. No retail data.
Local protocol fixture is not the production lobby server; only two
title-profile functions are stubbed (no registered simulation profile).

- Real WSS: 2 ordered client messages, 10000-byte fragmented receive,
  server ping/pong, and ACK.
- Real TLS: reject untrusted cert and wrong hostname (curl error 60).
- Reject binary and oversize frame; reject external plaintext and
  malformed URL inputs.
- Two independent patched native client processes opened real WSS sessions
  simultaneously: worker completion, welcome, stock hello/list/TURN request,
  rename, title/version-filtered list, clean local disconnect.
- Linked capability online ICE=true/WSS=true; LAN ICE=false/WSS=false.
- Mode contract 7/7. See evidence/wss-qualification.log.
- Initial native fixture omitted title/version fields and correctly failed
  the stock list filter. Fixed fixture; both actual native clients passed.

Run adapter-only: `python coop/qualify_wss.py` (requires Python websockets,
OpenSSL, C compiler and pkg-config libcurl). Full ROM-free native test:
`bash coop/qualify_wss_native.sh PINNED_PSXRECOMP PINNED_NET_INCLUDE ICE_ARCHIVE JUICE_ARCHIVE`.
The native script assumes independently verified archives from the prior
transport qualification. Both tests are one-shot and use temporary TLS keys.

CMake/Ninja unavailable here; actual title build, Windows certificate store
and packaging, production server and WAN gameplay, NAT and reconnect after
session loss are not qualified by the WSS tests. The TLS channel protects
signaling, **not** the game's peer UDP payloads. A publicly reachable,
authenticated compatible service and further integration testing remain
necessary. No merge, game assets, private key or user data included.

## Upstream references

- [Pinned runtime](https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/runtime/src/psx_lobby_client.c)
- [libcurl WebSocket overview](https://curl.se/libcurl/c/libcurl-ws.html)
- [curl_ws_send](https://curl.se/libcurl/c/curl_ws_send.html)
- [curl_ws_recv](https://curl.se/libcurl/c/curl_ws_recv.html)
- [TLS verification](https://curl.se/libcurl/c/CURLOPT_SSL_VERIFYPEER.html)

## Follow-up

See [COOP_WSS_SESSION.md](COOP_WSS_SESSION.md) for the actual two-process
WSS→lobby→ICE→input→STATE chain, phase-race fix and v70 integration.
