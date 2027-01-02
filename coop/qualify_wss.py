#!/usr/bin/env python3
"""One-shot localhost WSS qualification; temporary local CA, never an insecure client."""
import asyncio, pathlib, ssl, subprocess, tempfile, sys, json, os, logging
from websockets.asyncio.server import serve
ROOT=pathlib.Path(__file__).resolve().parent
def run(*a, **kw): return subprocess.run(a,check=True,**kw)
async def qualify(tmp):
    key,cert=tmp/'key.pem',tmp/'cert.pem'
    run('openssl','req','-x509','-newkey','rsa:2048','-nodes','-days','1',
        '-subj','/CN=localhost','-addext','subjectAltName=DNS:localhost',
        '-keyout',str(key),'-out',str(cert),stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    ctx=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    ctx.load_cert_chain(cert,key)
    errors=[]
    native_pass=[]
    async def handler(ws):
        try:
            mode=ws.request.path
            if mode.startswith('/native/'):
                name=mode.rsplit('/',1)[1]
                await ws.send(json.dumps(dict(op='welcome',player_id=name)))
                seen=set()
                async for raw in ws:
                    message=json.loads(raw)
                    op=message['op']
                    if op=='hello':
                        display=message['display_name']
                        assert display in (name,'renamed'), message
                        seen.add(display)
                    elif op=='list': seen.add('list')
                    elif op=='get_turn_credentials': seen.add('turn')
                    if {name,'renamed','list','turn'} <= seen:
                        await ws.send(json.dumps(dict(op='lobby_list',lobbies=[dict(lobby_id='test-room',name='Test',game_name='btj-transport-test',game_version='test')])))
                        native_pass.append(name)
                        await ws.wait_closed()
                        break
            elif mode=='/flow':
                assert await ws.recv()=='hello'
                assert await ws.recv()=='ready'
                pong=await ws.ping(b'btj')
                await asyncio.wait_for(pong,2)
                msg=''.join(chr(97+i%26) for i in range(10000))
                await ws.send([msg[:2000],msg[2000:8000],msg[8000:]])
                await ws.send('ack')
                await ws.wait_closed()
            elif mode=='/binary': await ws.send(b'forbidden'); await ws.wait_closed()
            elif mode=='/oversize': await ws.send('x'*20000); await ws.wait_closed()
        except Exception as e:
            errors.append(repr(e))
    logger=logging.getLogger('btj-wss-server'); logger.setLevel(logging.CRITICAL)
    async with serve(handler,'127.0.0.1',0,ssl=ctx,logger=logger) as server:
        port=server.sockets[0].getsockname()[1]
        for host,mode,trust,expect in [('localhost','flow',str(cert),'flow'),
            ('localhost','flow','-','reject'),('127.0.0.1','flow',str(cert),'reject'),
            ('localhost','binary',str(cert),'invalid'),('localhost','oversize',str(cert),'invalid')]:
            proc=await asyncio.create_subprocess_exec(str(tmp/'client'),f'wss://{host}:{port}/{mode}',trust,expect,
                stdout=asyncio.subprocess.PIPE,stderr=asyncio.subprocess.PIPE)
            out,err=await asyncio.wait_for(proc.communicate(),10)
            print(f'{host} {mode} {expect}: {out.decode().strip()} {err.decode().strip()}',flush=True)
            assert proc.returncode==0
        if len(sys.argv)>1:
            async def native(name):
                proc=await asyncio.create_subprocess_exec(sys.argv[1],f'wss://localhost:{port}/native/{name}',name,
                    env=dict(os.environ,BTJ_WSS_CA_FILE=str(cert)),stdout=asyncio.subprocess.PIPE,stderr=asyncio.subprocess.PIPE)
                out,err=await asyncio.wait_for(proc.communicate(),10)
                print(name,out.decode().strip(),err.decode().strip(),flush=True)
                assert proc.returncode==0
            await asyncio.gather(native('host'),native('guest'))
            assert sorted(native_pass)==['guest','host'],native_pass
        assert not errors,errors
if __name__=='__main__':
    with tempfile.TemporaryDirectory() as d:
        tmp=pathlib.Path(d)
        flags=subprocess.check_output(['pkg-config','--cflags','--libs','libcurl'],text=True).split()
        run('cc','-std=gnu11','-Wall','-Wextra','-Werror','-I'+str(ROOT),str(ROOT/'btj_wss.c'),
            str(ROOT/'tests/test_wss.c'),*flags,'-o',str(tmp/'client'))
        asyncio.run(qualify(tmp))
