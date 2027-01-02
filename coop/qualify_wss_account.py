#!/usr/bin/env python3
"""Single real TLS origin serving stock HTTP account exchange and WSS lobby."""
import asyncio, hashlib,hmac, json, os,pathlib,ssl,subprocess,sys,tempfile
from aiohttp import web
KEY="synthetic-device-secret"
PID="fixture-player"
NONCE="fixture-nonce"
async def main(probe):
    with tempfile.TemporaryDirectory() as td:
        d=pathlib.Path(td); cert=d/"cert.pem"; key=d/"key.pem"
        subprocess.run(["openssl","req","-x509","-newkey","rsa:2048","-nodes","-days","1","-subj","/CN=localhost","-addext","subjectAltName=DNS:localhost","-keyout",str(key),"-out",str(cert)],check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        ctx=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER);ctx.load_cert_chain(cert,key)
        ops=[]; hellos=[]; errors=[]; closed=asyncio.Event()
        async def auth(req):
            data=await req.json(); ops.append(req.path)
            assert data["player_id"]==PID
            if req.path=="/auth/challenge":return web.json_response({"nonce":NONCE})
            proof=hmac.new(hashlib.sha256(KEY.encode()).hexdigest().encode(),NONCE.encode(),hashlib.sha256).hexdigest()
            assert data["proof"]==proof and data["nonce"]==NONCE
            if req.path=="/auth/session":return web.json_response({"session":"fixture-session","handle":"same-name","discord_username":"Fixture"})
            assert req.path=="/auth/secret/revoke"
            return web.json_response({"ok":True})
        async def ws_handler(req):
            ws=web.WebSocketResponse();await ws.prepare(req)
            await ws.send_json({"op":"welcome","player_id":"fixture-seat"})
            try:
                async for msg in ws:
                    m=json.loads(msg.data)
                    if m["op"]=="hello":
                        assert m["display_name"]=="same-name"
                        hellos.append(m.get("session",""))
                        if m.get("session")=="fixture-session":
                            await ws.send_json({"op":"lobby_list","lobbies":[{"lobby_id":"test-room","name":"Test","game_name":"btj-auth-test","game_version":"test"}]})
            except Exception as e: errors.append(repr(e))
            finally: closed.set()
            return ws
        app=web.Application();app.router.add_post("/auth/{tail:.*}",auth);app.router.add_get("/lobby",ws_handler)
        runner=web.AppRunner(app);await runner.setup();site=web.TCPSite(runner,"127.0.0.1",0,ssl_context=ctx);await site.start()
        p=None
        try:
            port=site._server.sockets[0].getsockname()[1]
            base=d/"credential";origin=f"https://localhost:{port}/"
            secret=pathlib.Path(str(base)+"."+hashlib.sha256(origin.encode()).hexdigest())
            secret.write_text(f"{PID} {KEY}\n");secret.chmod(0o600)
            p=await asyncio.create_subprocess_exec(probe,f"wss://localhost:{port}/lobby",str(base),env=dict(os.environ,BTJ_WSS_CA_FILE=str(cert)),stdout=asyncio.subprocess.PIPE,stderr=asyncio.subprocess.PIPE)
            out,err=await asyncio.wait_for(p.communicate(),25)
            print(out.decode(),end="");print(err.decode(),end="")
            assert p.returncode==0 and not errors
            await asyncio.wait_for(closed.wait(),2)
            assert hellos==["","fixture-session"],hellos
            assert ops==["/auth/challenge","/auth/session","/auth/challenge","/auth/secret/revoke"],ops
            assert not secret.exists()
            print("Combined HTTPS/WSS: PASS guest->signed in->revoked->closed")
        finally:
            if p and p.returncode is None:p.kill();await p.wait()
            await runner.cleanup()
if __name__=="__main__":asyncio.run(main(sys.argv[1]))
