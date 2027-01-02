# Online account TLS and same-account checkpoint recovery (netepoch6)

This is an online-only adaptation of the pinned recomp-net account
library (7a4d330ecf995b881d167234da3c0b01675fd512) and PSXRecomp native
lobby. No parallel identity service, no new account protocol, no title
recreation, no new gameplay networking. Actual upstream server already
returns the stable verified account in its member rows, distinct from
its ephemeral connection player_id. Existing pairing/challenge/HMAC,
session JWT, sign-out and server account verification remain in place.
References:
- https://github.com/RetroPortingToolKit/recomp-net
- https://github.com/RetroPortingToolKit/recomp-net-server
- https://github.com/RetroPortingToolKit/recomp-net/blob/7a4d330ecf995b881d167234da3c0b01675fd512/src/auth/rnet_auth.c

## Changes
The pinned account worker stripped wss:// then opened a plaintext HTTP
socket; the WSS lobby alone did not secure account secrets. The online
build now uses the already-required libcurl HTTPS transport for the
existing endpoints. Verify peer+hostname, TLS >=1.2, no redirects,
no proxy fallback, bounded body/timeouts, no plaintext account traffic.
Existing guest LAN connections still work. Same CA environment
BTJ_WSS_CA_FILE for local fixture/private PKI. Existing key format kept
but account file name is scoped by SHA-256 of exact HTTPS origin.
No automatic import, overwrite or deletion of old unscoped credentials;
existing users may need to sign in again. Account origin pinned for the
process: switching to another server permits guest mode but requires a
restart for account sign-in. No old JWT is transmitted to the new origin.
Only after signed-in state is published does the WSS client send JWT to
that exact origin; a late sign-in sends hello even if name is unchanged.
Sign-out closes signed-in WSS socket because upstream server never
downgrades an existing connection to guest. Existing worker's
threading/storage implementation is retained, not a complete security audit.

Host checkpoint recovery captures the server-stamped guest account at
match start. A hard-loss ticket for a signed-in guest can only recover
to the same account, even with a new connection ID or name. Missing
seat or wrong account refuses LOAD, preserving a valid ticket for retry.
If the original seat was anonymous, the host's decision to start the
same room remains the admission policy (not proof of personal identity).
An explicit startup slot is still a developer-selected restore; no
long-term guest identity persisted to an independent save format.
Existing manual SAVE/LOAD, checkpoint events, two-slot rotation and
stock ready/resync unchanged. netepoch6 isolates from earlier online
builds; old online PSTs may not be compatible.

## Evidence
- Actual pinned rnet_auth source blob 984f133f9c88d6ea78d67602f9cf4f23a40878a9
  and CMake blob d126599c7fc7129d38f6ac958818741c95403f4d. Actual C unit
  compiled with libcurl 8.14.1; patched static/module CMake links supplied
  but full CMake/Windows title build not run.
- Six actual TLS cases, repeated: valid verified challenge/proof,
  untrusted CA, wrong hostname, redirect refusal, oversized reply refusal,
  plaintext refusal. No HTTP request on rejected TLS/plaintext, no secret
  deletion on temporary failures, legacy file unchanged. Origin switch
  rejects token disclosure. Synthetic test credentials only.
- Same-origin HTTPS and WSS on one TLS socket service with actual
  pinned lobby and account code: anonymous hello, late stored-key session
  redemption with unchanged display name, authenticated hello, revoke,
  disconnect. Local aiohttp fixture; no real Discord OAuth/server account.
- Actual WSS/ICE/real libjuice network fixture 6/6 scenarios, 12 sessions,
  24 peer match runs; three hard losses, new connection IDs with the same
  fixture server-stamped account, recovery using actual SAVE/LOAD
  transport; all 262144 synthetic bytes, digest b828dbff. Account mismatch
  and missing seat covered by 112 C adapter checks and ASan/UBSan 112
  (LeakSanitizer disabled in container); 16 Python checks.
- No production Rust server, public WAN or native full campaign execution,
  real OAuth, encrypted gameplay UDP/DTLS, authenticated anonymous
  recovery, seamless in-level reconnect, host migration, or full Windows
  build qualification. TLS protects signaling/account HTTP, NOT all
  gameplay packets. No telemetry, service deployment or scheduled work.

The actual current online branch merges Ember's latest retained Level09
constructor and cold-source menu evidence with prior native v73.1.
