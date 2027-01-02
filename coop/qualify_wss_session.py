#!/usr/bin/env python3
"""One-shot localhost WSS/ICE full-chain test; fixture signaling, no retail data."""
import asyncio, json, os, pathlib, ssl, subprocess, tempfile, sys, re, logging
from websockets.asyncio.server import serve
from websockets.exceptions import ConnectionClosed

class Room:
    def __init__(self, mode, turn_port, recovery=False):
        self.mode=mode; self.turn_port=turn_port; self.recovery=recovery; self.guest="peer1"; self.departed=False; self.rejoin_replays=0
        self.peers={}; self.ready={}; self.seats=set(); self.ops=[]; self.signals=0
        self.started=False; self.caps={}; self.lock=asyncio.Lock(); self.errors=[]; self.late=[]; self.replayed=0; self.early=0; self.stale=0; self.guest_launched=False
        self.session=0x42544A10+mode; self.starts=0; self.last_launch={}
    def state(self, op, name=None):
        slots=[dict(slot=i,player_id=player,display_name=player, account="test-host-account" if i==0 else "test-guest-account",
                    ready=self.ready.get(player,False)) for i, player in enumerate(('peer0',self.guest)) if player in self.seats]
        return dict(op=op,lobby_id='test-room',host_player_id='peer0',
            local_slot=0 if name=='peer0' else 1,session_id=self.session if self.started else 1,max_slots=2,
            player_count=len(slots),all_ready=len(slots)==2 and all(s['ready'] for s in slots),
            slots=slots,host_endpoint='127.0.0.1:7777',guest_endpoint='127.0.0.1:7778',
            match_caps=self.caps)
    async def send(self,name,msg):
        await self.peers[name].send(json.dumps(msg,separators=(',',':')))
    async def broadcast(self,op,**kwargs):
        for name in sorted(self.seats):
            await self.send(name,dict(self.state(op,name),**kwargs))
    async def handler(self, ws):
        name=ws.request.path.rsplit('/',1)[1]
        try:
            assert name in ('peer0','peer1','peer1r') and name not in self.peers
            async with self.lock:
                self.peers[name]=ws
                await self.send(name,dict(op='welcome',player_id=name))
            async for raw in ws:
                msg=json.loads(raw); op=msg['op']
                async with self.lock:
                    if op=='hello':
                        assert msg['game_name']=='btj-chain-test'
                        self.ops.append((name,op))
                    elif op=='get_turn_credentials':
                        await self.send(name,dict(op='turn_credentials',ok=True,
                            stun_host='127.0.0.1',stun_port=self.turn_port,turn_host='127.0.0.1',
                            turn_port=self.turn_port,username='btj-local-test',
                            password='local-test-credential',ttl_secs=120))
                        self.ops.append((name,op))
                    elif op=='list':
                        rows=[dict(lobby_id='test-room',name='test-room',game_name='btj-chain-test',
                            game_version='test',player_count=len(self.seats),max_slots=2)] if 'peer0' in self.seats else []
                        await self.send(name,dict(op='lobby_list',lobbies=rows))
                    elif op=='create':
                        assert name=='peer0' and not self.seats and msg['max_slots']==2
                        self.seats.add(name); self.caps=msg.get('match_caps',{})
                        await self.send(name,self.state('created',name)); self.ops.append((name,op))
                    elif op=='join':
                        assert name in ('peer1','peer1r') and self.seats=={'peer0'} and msg['lobby_id']=='test-room'
                        self.guest=name; self.ready.clear()
                        self.seats.add(name); await self.send(name,self.state('joined',name))
                        if name=='peer1r':
                            assert self.recovery and self.departed
                            # A new WSS connection has no local launch history; send the previous launch.
                            await self.send(name,self.last_launch['peer1'])
                            await self.send(name,dict(self.state('lobby_update',name),lobby_id='abandoned-room',player_count=1))
                            await self.send(name,dict(self.state('lobby_update',name),session_id=self.session-1,player_count=1))
                            self.rejoin_replays+=3
                        await self.broadcast('lobby_update'); self.ops.append((name,op))
                    elif op=='set_ready':
                        assert name in self.seats
                        self.ready[name]=msg['ready']; await self.broadcast('lobby_update')
                        self.ops.append((name,op))
                    elif op=='start':
                        assert name=='peer0' and self.seats=={'peer0',self.guest} and len(self.ready)==2 and all(self.ready.values())
                        self.caps=msg.get('match_caps',self.caps)
                        assert self.caps.get('force_turn',False)==(self.mode==1),self.caps
                        self.starts+=1; self.session+=1; self.ready.clear()
                        self.started=True; self.guest_launched=False
                        if self.last_launch:
                            for n, old in self.last_launch.items():
                                if n in self.seats: await self.send(n,old)
                        self.last_launch['peer0']=dict(self.state('launch','peer0'),transport='ice')
                        await self.send('peer0',self.last_launch['peer0'])
                        self.ops.append((name,op))
                        # Deliberately delay guest LAUNCH until the host's first game SDP.
                    elif op=='signal':
                        assert name in self.seats and msg['lobby_id']=='test-room'
                        other=self.guest if name=='peer0' else 'peer0'
                        if other in self.seats:
                            signal=dict(op='signal',lobby_id='test-room',
                                from_player_id=name,type=msg['type'],flag=msg.get('flag',0),text=msg['text'])
                            if msg.get('flag',0)&0x100:
                                self.late.append((other,signal))
                            else:
                                if self.started: self.signals+=1
                                if self.started and name=='peer0' and not self.guest_launched and signal['text'].startswith('BTJ1'):
                                    assert signal['type']==1
                                    # Same real SDP with the prior epoch: must not be queued for this match.
                                    stale=dict(signal,text=f'BTJ1{self.session-1:08x}:'+signal['text'][13:])
                                    await self.send(other,stale); self.stale+=1
                                    await self.send(other,signal); self.early+=1
                                    self.last_launch[self.guest]=dict(self.state('launch',self.guest),transport='ice')
                                    await self.send(self.guest,self.last_launch[self.guest])
                                    self.guest_launched=True
                                    for target, old in self.late:
                                        if target in self.seats:
                                            await self.send(target,old); self.replayed+=1
                                    self.late.clear()
                                else:
                                    await self.send(other,signal)
                    elif op in ('set_host_endpoint','path_report','host_relay_report','host_ice_report','host_ice_path','ice_path_report'):
                        pass
                    else:
                        raise AssertionError(f'unexpected op {op}')
        except ConnectionClosed:
            pass  # client closes the TLS socket; result/exit checks catch premature loss
        except Exception as e:
            self.errors.append(repr(e))
            await ws.close()
        finally:
            if self.recovery and name=='peer1':
                async with self.lock:
                    self.seats.discard(name); self.peers.pop(name,None); self.ready.clear()
                    self.departed=True
                    if 'peer0' in self.seats:
                        try: await self.broadcast('lobby_update')
                        except ConnectionClosed: pass

async def scenario(mode, cert, ctx, client, port, recovery=False):
    room=Room(mode,port,recovery)
    logger=logging.getLogger('btj-chain');logger.setLevel(logging.CRITICAL)
    procs=[]
    async with serve(room.handler,'127.0.0.1',0,ssl=ctx,logger=logger) as server:
        webport=server.sockets[0].getsockname()[1]
        try:
            for i in range(2):
                proc=await asyncio.create_subprocess_exec(client,f'wss://localhost:{webport}/peer{i}',str(i),str(mode),*([('host','crash')[i]] if recovery else []),
                    env=dict(os.environ,BTJ_WSS_CA_FILE=str(cert)),stdout=asyncio.subprocess.PIPE,stderr=asyncio.subprocess.PIPE)
                procs.append(proc)
            if recovery:
                crashed=await asyncio.wait_for(procs[1].communicate(),45)
                assert procs[1].returncode==42,(crashed,room.errors)
                for _ in range(1000):
                    if room.departed: break
                    await asyncio.sleep(.01)
                assert room.departed
                proc=await asyncio.create_subprocess_exec(client,f'wss://localhost:{webport}/peer1r','1',str(mode),'replacement',
                    env=dict(os.environ,BTJ_WSS_CA_FILE=str(cert)),stdout=asyncio.subprocess.PIPE,stderr=asyncio.subprocess.PIPE)
                procs.append(proc)
                results=await asyncio.wait_for(asyncio.gather(procs[0].communicate(),proc.communicate()),90)
                results=[results[0],crashed,results[1]]
            else:
                results=await asyncio.wait_for(asyncio.gather(*(p.communicate() for p in procs)),90)
            digests=[]
            for i,(out,err) in enumerate(results):
                print(f'mode={mode} peer={i}\n{out.decode()}',end='',flush=True)
                expected=42 if recovery and i==1 else 0
                if procs[i].returncode!=expected: print(err.decode(),flush=True)
            for i,(out,err) in enumerate(results):
                expected=42 if recovery and i==1 else 0
                assert procs[i].returncode==expected,(mode,i,room.errors)
                if recovery and i==0: assert 'HARD LOSS seat=0 timeout=1 bye=0' in out.decode()
                if recovery and i==0: assert 'CHECKPOINT POLICY restored=2 partial_alternate_ignored=1' in out.decode()
                if not recovery or i!=1: assert f'LOAD SYNC seat={min(i,1)} ready=1 resync=1' in out.decode()
                matches=list(re.finditer(r'DONE seat=(\d+) ticks=160 digest=([0-9a-f]{8}) state=262144 signals=(\d+) blocked=(\d+) turn=(\d+)',out.decode()))
                assert len(matches)==(1 if recovery and i else 2)
                for m in matches:
                    assert int(m[1])==min(i,1) and int(m[3])>0 and (not mode or int(m[5])>0)
                    digests.append(m[2])
            assert len(set(digests))==1 and room.started and room.signals>0 and room.replayed>0 and room.early==2 and room.stale==2 and room.starts==2
            assert not room.errors,room.errors
            assert room.ops.count(("peer0","start"))==2 and room.ops.count(("peer0","create"))==1 and room.ops.count(("peer1","join"))==1
            assert {('peer0','create'),('peer1','join'),('peer0','set_ready'),('peer1','set_ready'),('peer0','start'),
                ('peer0','get_turn_credentials'),('peer1','get_turn_credentials')}<=set(room.ops)
            if recovery:
                assert room.ops.count(("peer1r","join"))==1 and room.rejoin_replays==3
            print(f'{"RECOVERY" if recovery else "CHAIN"} PASS mode={mode} signals={room.signals} late_rtt={room.replayed} early_match={room.early} stale_epoch={room.stale} digest={digests[0]}',flush=True)
        finally:
            for p in procs:
                if p.returncode is None: p.kill()
            await asyncio.gather(*(p.wait() for p in procs))
async def main(client, turn):
    with tempfile.TemporaryDirectory() as d:
        key=pathlib.Path(d)/'key.pem'; cert=pathlib.Path(d)/'cert.pem'
        subprocess.run(['openssl','req','-x509','-newkey','rsa:2048','-nodes','-days','1',
            '-subj','/CN=localhost','-addext','subjectAltName=DNS:localhost',
            '-keyout',str(key),'-out',str(cert)],check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        ctx=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER); ctx.load_cert_chain(cert,key)
        for mode in range(3):
            for recovery in (False,True):
                # Isolate cases: dead client's TURN allocations intentionally
                # survive until expiration inside each recovery scenario.
                proc=await asyncio.create_subprocess_exec(turn,stdin=asyncio.subprocess.PIPE,stdout=asyncio.subprocess.PIPE)
                try:
                    port=int(await asyncio.wait_for(proc.stdout.readline(),3))
                    await scenario(mode,cert,ctx,client,port,recovery)
                finally:
                    proc.stdin.close()
                    await asyncio.wait_for(proc.wait(),5)
                    assert proc.returncode==0
if __name__=='__main__':
    assert len(sys.argv)==3
    asyncio.run(main(*sys.argv[1:]))
