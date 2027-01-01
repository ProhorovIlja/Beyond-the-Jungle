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
