#!/usr/bin/env python3
"""Real TLS, actual recomp-net stored-key challenge/proof; synthetic credentials."""
import hashlib, hmac, http.server, json, os, pathlib, ssl, subprocess, sys, tempfile, threading
class Server(http.server.ThreadingHTTPServer):
    def handle_error(self, request, client_address):
        if isinstance(sys.exc_info()[1], (BrokenPipeError, ConnectionResetError, ssl.SSLError)):
            return # rejected TLS handshake, before HTTP
        self.errors.append(repr(sys.exc_info()[1]))
        super().handle_error(request, client_address)
KEY="synthetic-device-secret"
PID="fixture-player"
NONCE="fixture-nonce"
class Handler(http.server.BaseHTTPRequestHandler):
    def log_message(self,*args): pass
    def do_POST(self):
        self.server.calls.append(self.path)
        msg=json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        assert msg["player_id"]==PID
        if self.server.mode=="redirect":
            self.send_response(302); self.send_header("Location","/auth/forbidden"); self.end_headers(); return
        if self.server.mode=="oversize":
            payload=b"x"*10000
        elif self.path=="/auth/challenge":
            payload=json.dumps({"nonce":NONCE}).encode()
        elif self.path=="/auth/session":
            expected=hmac.new(hashlib.sha256(KEY.encode()).hexdigest().encode(),NONCE.encode(),hashlib.sha256).hexdigest()
            assert msg["proof"]==expected and msg["nonce"]==NONCE and KEY not in str(msg)
            payload=json.dumps({"session":"fixture-session","handle":"Fixture","discord_username":"Fixture"}).encode()
        else: raise AssertionError(self.path)
        self.send_response(200);self.send_header("Content-Length",str(len(payload)));self.end_headers()
        self.wfile.write(payload)
def main(probe):
    with tempfile.TemporaryDirectory() as td:
        d=pathlib.Path(td)
        cert=d/"cert.pem"; key=d/"key.pem"
        subprocess.run(["openssl","req","-x509","-newkey","rsa:2048","-nodes","-days","1","-subj","/CN=localhost","-addext","subjectAltName=DNS:localhost","-keyout",str(key),"-out",str(cert)],check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        server=Server(("127.0.0.1",0),Handler)
        ctx=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER);ctx.load_cert_chain(cert,key)
        server.socket=ctx.wrap_socket(server.socket,server_side=True)
        server.calls=[];server.errors=[];server.mode="ok"
        t=threading.Thread(target=server.serve_forever);t.start()
        try:
            port=server.server_port
            for name,host,scheme,trust,mode,success,expected in [
                ("valid","localhost","wss",True,"ok",1,2),
                ("untrusted","localhost","wss",False,"ok",0,0),
                ("wrong-host","127.0.0.1","wss",True,"ok",0,0),
                ("redirect","localhost","wss",True,"redirect",0,3),
                ("oversize","localhost","wss",True,"oversize",0,3),
                ("plaintext","localhost","ws",True,"ok",0,0),
            ]:
                base=d/name; origin=f"https://{host}:{port}/"
                file=pathlib.Path(str(base)+"."+hashlib.sha256(origin.encode()).hexdigest())
                file.write_text(f"{PID} {KEY}\n");file.chmod(0o600)
                legacy=base;legacy.write_text("untouched legacy credential\n")
                server.calls.clear();server.mode=mode
                env=dict(os.environ);env.pop("BTJ_WSS_CA_FILE",None)
                if trust:env["BTJ_WSS_CA_FILE"]=str(cert)
                subprocess.run([probe,f"{scheme}://{host}:{port}/lobby",str(base),str(success)],env=env,check=True,timeout=25)
                assert len(server.calls)==expected and not server.errors,(name,server.calls,server.errors)
                assert "/auth/forbidden" not in server.calls
                assert file.read_text()==f"{PID} {KEY}\n" and legacy.read_text()=="untouched legacy credential\n"
                print(f"{name}: PASS requests={expected}",flush=True)
        finally:
            server.shutdown();t.join();server.server_close()
if __name__=="__main__": main(sys.argv[1])
