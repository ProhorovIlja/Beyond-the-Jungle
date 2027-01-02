"""Append actual original overlay constructor/controller callbacks to the stock runtime config."""
import json,sys,re
from pathlib import Path
p=Path(sys.argv[1]);e=Path(__file__).with_name('evidence')/'v49-overlay-manifest.json';rows=json.loads(e.read_text())['overlays'];sites=set()
for row in rows.values():
 sites.add(int(row['controller'],16));sites.update(int(x['entry'],16) for x in row['constructor_candidates'])
render=Path(__file__).with_name('btj_native_render_binding_contract.h')
for line in render.read_text().splitlines():
 if line.startswith('    {'):
  fields=re.findall(r'0x([0-9a-f]+)u',line);sites.add(int(fields[1],16))
lines=p.read_text().splitlines(keepends=True);ix=[i for i,v in enumerate(lines) if v.startswith('mod_function_entry_funcs = [')]
if len(ix)!=1:raise SystemExit('missing original framework function-entry config')
i=ix[0];current=json.loads(lines[i].split('=',1)[1]);current_int={int(x,16) for x in current};lines[i]='mod_function_entry_funcs = '+json.dumps(current+[f'0x{x:08X}' for x in sorted(sites-current_int)])+'\n';p.write_text(''.join(lines))

# Actual original first shared region-list count read per main overlay.
world=Path(__file__).with_name('btj_native_world_binding_contract.h');gates=set()
for line in world.read_text().splitlines():
 if line.startswith('    {'):
  fields=re.findall(r'0x([0-9a-f]+)u',line);gates.add(int(fields[2],16))
lines=p.read_text().splitlines(keepends=True);ix=[i for i,v in enumerate(lines) if v.startswith('mod_instruction_sites = [')]
if len(ix)!=1:raise SystemExit('missing original framework instruction-hook config')
i=ix[0];current=json.loads(lines[i].split('=',1)[1]);current_int={int(x,16) for x in current};lines[i]='mod_instruction_sites = '+json.dumps(current+[f'0x{x:08X}' for x in sorted(gates-current_int)])+'\n';p.write_text(''.join(lines))

# Native pickup region entry/finalizer and exact source instruction hooks.
pickup=Path(__file__).with_name('btj_native_pickup_binding_contract.h');entry_sites=set();instruction_sites=set()
for line in pickup.read_text().splitlines():
 if not line.startswith('    {'):continue
 fields=re.findall(r'0x([0-9a-f]+)u',line.split(',"')[0]);entry_sites.update((int(fields[1],16),int(fields[3],16)));instruction_sites.add(int(fields[5],16))
 instruction_sites.update(int(x,16) for x in re.findall(r'\{0x([0-9a-f]+)u,0x[0-9a-f]+u,\d+u,\d+u,"',line))
for key,sites in [('mod_function_entry_funcs',entry_sites),('mod_instruction_sites',instruction_sites)]:
 lines=p.read_text().splitlines(keepends=True);ix=[i for i,v in enumerate(lines) if v.startswith(key+' = [')]
 if len(ix)!=1:raise SystemExit('missing original framework config '+key)
 i=ix[0];current=json.loads(lines[i].split('=',1)[1]);current_int={int(x,16) for x in current};lines[i]=key+' = '+json.dumps(current+[f'0x{x:08X}' for x in sorted(sites-current_int)])+'\n';p.write_text(''.join(lines))

# Native original energy-column contact site, distinct exact overlay opcode.
heal=Path(__file__).with_name('btj_native_heal_binding_contract.h');gates=set()
for line in heal.read_text().splitlines():
 if line.startswith('    {'):
  fields=re.findall(r'0x([0-9a-f]+)u',line);gates.add(int(fields[1],16))
lines=p.read_text().splitlines(keepends=True);ix=[i for i,v in enumerate(lines) if v.startswith('mod_instruction_sites = [')]
if len(ix)!=1:raise SystemExit('missing original mechanism instruction hook config')
i=ix[0];current=json.loads(lines[i].split('=',1)[1]);current_int={int(x,16) for x in current};lines[i]='mod_instruction_sites = '+json.dumps(current+[f'0x{x:08X}' for x in sorted(gates-current_int)])+'\n';p.write_text(''.join(lines))

# Source-identified all-type enemy dispatch root, main loop and native call/return sites.
enemy=Path(__file__).with_name('btj_native_enemy_binding_contract.h');gates=set()
for line in enemy.read_text().splitlines():
 if not line.startswith('    {'):continue
 fields=re.findall(r'0x([0-9a-f]+)u',line.split(',"')[0]);gates.update((int(fields[5],16),int(fields[8],16)))
 for call,ret in re.findall(r'\{0x([0-9a-f]+)u,0x[0-9a-f]+u,0x([0-9a-f]+)u,0x[0-9a-f]+u,0x[0-9a-f]+u,"',line):gates.update((int(call,16),int(ret,16)))
lines=p.read_text().splitlines(keepends=True);ix=[i for i,v in enumerate(lines) if v.startswith('mod_instruction_sites = [')]
if len(ix)!=1:raise SystemExit('missing original enemy instruction-hook config')
i=ix[0];current=json.loads(lines[i].split('=',1)[1]);current_int={int(x,16) for x in current};lines[i]='mod_instruction_sites = '+json.dumps(current+[f'0x{x:08X}' for x in sorted(gates-current_int)])+'\n';p.write_text(''.join(lines))

# Exact original special-mechanic/static object loop contact and retirement.
mechanism=Path(__file__).with_name('btj_native_mechanism_binding_contract.h');gates=set()
for line in mechanism.read_text().splitlines():
 if not line.startswith('    {'):continue
 for row in re.findall(r'\{((?:0x[0-9a-f]+u,){24})"',line):
  fields=re.findall(r'0x([0-9a-f]+)u',row);gates.update(int(fields[i],16) for i in (2,8,10,12,14,17,21) if int(fields[i],16))
lines=p.read_text().splitlines(keepends=True);ix=[i for i,v in enumerate(lines) if v.startswith('mod_instruction_sites = [')]
if len(ix)!=1:raise SystemExit('missing original mechanism instruction-hook config')
i=ix[0];current=json.loads(lines[i].split('=',1)[1]);current_int={int(x,16) for x in current};lines[i]='mod_instruction_sites = '+json.dumps(current+[f'0x{x:08X}' for x in sorted(gates-current_int)])+'\n';p.write_text(''.join(lines))

# Verified bounded original action-only spans. No extra world dispatch.
action=Path(__file__).with_name('btj_native_action_binding_contract.h');gates=set()
for line in action.read_text().splitlines():
 if not line.startswith('    {'):continue
 fields=re.findall(r'0x([0-9a-f]+)u',line.split(',"')[0]);gates.update((int(fields[2],16),int(fields[3],16)))
lines=p.read_text().splitlines(keepends=True);ix=[i for i,v in enumerate(lines) if v.startswith('mod_instruction_sites = [')]
if len(ix)!=1:raise SystemExit('missing original action instruction-hook config')
i=ix[0];current=json.loads(lines[i].split('=',1)[1]);current_int={int(x,16) for x in current};lines[i]='mod_instruction_sites = '+json.dumps(current+[f'0x{x:08X}' for x in sorted(gates-current_int)])+'\n';p.write_text(''.join(lines))

# Original static-object exit and result commit sites for all main overlays.
exit_header=Path(__file__).with_name('btj_native_exit_binding_contract.h');gates=set()
for line in exit_header.read_text().splitlines():
 if not line.startswith('    {'):continue
 fields=re.findall(r'0x([0-9a-f]+)u',line.split(',"')[0]);gates.update((int(fields[1],16),int(fields[6],16)))
lines=p.read_text().splitlines(keepends=True);ix=[i for i,v in enumerate(lines) if v.startswith('mod_instruction_sites = [')]
if len(ix)!=1:raise SystemExit('missing original exit instruction-hook config')
i=ix[0];current=json.loads(lines[i].split('=',1)[1]);current_int={int(x,16) for x in current};lines[i]='mod_instruction_sites = '+json.dumps(current+[f'0x{x:08X}' for x in sorted(gates-current_int)])+'\n';p.write_text(''.join(lines))

# Original results screen native confirmation and source-computed life bonus.
result=Path(__file__).with_name('btj_native_result_binding_contract.h');gates=set()
for line in result.read_text().splitlines():
 if not line.startswith('    {'):continue
 fields=re.findall(r'0x([0-9a-f]+)u',line.split(',"')[0]);gates.update((int(fields[2],16),int(fields[6],16),int(fields[9],16)))
lines=p.read_text().splitlines(keepends=True);ix=[i for i,v in enumerate(lines) if v.startswith('mod_instruction_sites = [')]
if len(ix)!=1:raise SystemExit('missing original result instruction-hook config')
i=ix[0];current=json.loads(lines[i].split('=',1)[1]);current_int={int(x,16) for x in current};lines[i]='mod_instruction_sites = '+json.dumps(current+[f'0x{x:08X}' for x in sorted(gates-current_int)])+'\n';p.write_text(''.join(lines))

# Explicit qualification profile only; ordinary campaign config unchanged.
if '--boss-handoff' in sys.argv[2:]:
 controllers=Path(__file__).with_name('btj_native_boss_controller_contract.h')
 factories=Path(__file__).with_name('btj_native_boss_factory_contract.h')
 entry=set();ret=set()
 for line in controllers.read_text().splitlines():
  if line.startswith('    {'):
   fields=re.findall(r'0x([0-9a-f]+)u',line);entry.add(int(fields[2],16));ret.add(int(fields[4],16))
 for line in factories.read_text().splitlines():
  if line.startswith('    {'):
   fields=re.findall(r'0x([0-9a-f]+)u',line);entry.add(int(fields[4],16))
 target=Path(__file__).with_name('btj_native_boss_target_contract.h')
 for line in target.read_text().splitlines():
  if line.startswith('    {'):
   fields=re.findall(r'0x([0-9a-f]+)u',line);ret.add(int(fields[0],16))
 aim=Path(__file__).with_name('btj_native_boss_aim_contract.h')
 for line in aim.read_text().splitlines():
  if line.startswith('    {'):
   fields=re.findall(r'0x([0-9a-f]+)u',line);ret.add(int(fields[1],16))
 result=Path(__file__).with_name('btj_native_boss_result_contract.h')
 for line in result.read_text().splitlines():
  if line.startswith('    {'):
   ret.add(int(re.findall(r'0x([0-9a-f]+)u',line)[0],16))
 ret.update((0x80020a60,0x8002d3d4,0x8002d74c,0x8002d7d8,0x8002bfa0,0x8001bda8,0x8001bc20,0x80023a3c,0x80023a54,0x80023a70)) # private source-contact boundary; no callback in normal build
 shared=Path(__file__).with_name('btj_native_boss_shared_gates_contract.h')
 for line in shared.read_text().splitlines():
  if line.startswith('    {'):
   fields=re.findall(r'0x([0-9a-f]+)u',line)
   if len(re.findall(r'"[0-9a-f]{64}"',line))==2:entry.add(int(fields[1],16))
   else:ret.add(int(fields[0],16))
 render=Path(__file__).with_name('btj_native_boss_render_contract.h')
 for line in render.read_text().splitlines():
  if line.startswith('    {'):
   fields=[int(v,16) for v in re.findall(r'0x([0-9a-f]+)u',line.split(',"')[0])]
   ret.add(fields[2]);entry.update((fields[5],fields[6],fields[12],fields[15],fields[16]))
 for key,sites in [('mod_function_entry_funcs',entry),('mod_instruction_sites',ret)]:
  lines=p.read_text().splitlines(keepends=True);ix=[i for i,v in enumerate(lines)if v.startswith(key+' = [')]
  if len(ix)!=1:raise SystemExit('missing configuration: '+key)
  i=ix[0];current=json.loads(lines[i].split('=',1)[1]);current_int={int(x,16)for x in current}
  lines[i]=key+' = '+json.dumps(current+[f'0x{x:08X}' for x in sorted(sites-current_int)])+'\n'
  p.write_text(''.join(lines))

# Only the explicit source-scene qualification profile can intercept the
# original shell loader. No production profile registers this shortcut.
if '--scene-route' in sys.argv[2:]:
 lines=p.read_text().splitlines(keepends=True)
 ix=[i for i,v in enumerate(lines) if v.startswith('mod_function_entry_funcs = [')]
 if len(ix)!=1:raise SystemExit('missing original function-entry config')
 i=ix[0];current=json.loads(lines[i].split('=',1)[1])
 if 0x80020780 not in {int(x,16) for x in current}:current.append('0x80020780')
 lines[i]='mod_function_entry_funcs = '+json.dumps(current)+'\n'
 p.write_text(''.join(lines))

# Source no-card continue branches; only fresh co-op stage gate may use them.
password=Path(__file__).with_name('btj_native_password_continue_contract.h')
gates=set()
for line in password.read_text().splitlines():
 if line.startswith('    {'):
  fields=re.findall(r'0x([0-9a-f]+)u',line);gates.add(int(fields[1],16))
assert len(gates)==11
lines=p.read_text().splitlines(keepends=True)
ix=[i for i,v in enumerate(lines)if v.startswith('mod_instruction_sites = [')]
assert len(ix)==1
i=ix[0];current=json.loads(lines[i].split('=',1)[1]);current_int={int(x,16)for x in current}
lines[i]='mod_instruction_sites = '+json.dumps(current+[f'0x{x:08X}'for x in sorted(gates-current_int)])+'\n'
p.write_text(''.join(lines))

# Original camera scanner's device-effect gates (not ordinary camera branches).
rows=Path(__file__).with_name('btj_native_camera_audio_contract.h').read_text().splitlines();gates=set();entries=set()
for row in rows:
 if not row.startswith('    {'):continue
 fields=[int(v,16) for v in re.findall(r'0x([0-9a-f]+)u',row.split(',"')[0])]
 gates.update((fields[1],fields[3]))
 if fields[5]:entries.add(fields[5])
for key,values in [('mod_instruction_sites',gates),('mod_function_entry_funcs',entries)]:
 lines=p.read_text().splitlines(keepends=True);ix=[i for i,v in enumerate(lines)if v.startswith(key+' = [')];assert len(ix)==1
 i=ix[0];current=json.loads(lines[i].split('=',1)[1]);old={int(v,16)for v in current}
 lines[i]=key+' = '+json.dumps(current+[f'0x{x:08X}'for x in sorted(values-old)])+'\n';p.write_text(''.join(lines))

# Original native death-animation completion branches, guarded at runtime.
if '--boss-handoff' in sys.argv[2:]:
 rows=Path(__file__).with_name('btj_native_boss_lifecycle_contract.h').read_text().splitlines();gates=set()
 for row in rows:
  if row.startswith('    {'):
   fields=[int(v,16) for v in re.findall(r'0x([0-9a-f]+)u',row.split(',"')[0])];gates.add(fields[6])
 lines=p.read_text().splitlines(keepends=True);ix=[i for i,v in enumerate(lines)if v.startswith('mod_instruction_sites = [')];assert len(ix)==1
 i=ix[0];current=json.loads(lines[i].split('=',1)[1]);old={int(v,16)for v in current};lines[i]='mod_instruction_sites = '+json.dumps(current+[f'0x{x:08X}'for x in sorted(gates-old)])+'\n';p.write_text(''.join(lines))

# Original results frame clear helpers; no simulation or menu replacement.
rows=Path(__file__).with_name('btj_native_result_autosave_contract.h').read_text().splitlines();entries=set()
for row in rows:
 if row.startswith('    {'):entries.add(int(re.findall(r'0x([0-9a-f]+)u',row)[1],16))
lines=p.read_text().splitlines(keepends=True);ix=[i for i,v in enumerate(lines)if v.startswith('mod_function_entry_funcs = [')];assert len(ix)==1
i=ix[0];current=json.loads(lines[i].split('=',1)[1]);old={int(v,16)for v in current};lines[i]='mod_function_entry_funcs = '+json.dumps(current+[f'0x{x:08X}'for x in sorted(entries-old)])+'\n';p.write_text(''.join(lines))
