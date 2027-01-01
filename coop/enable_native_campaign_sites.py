"""Append actual original overlay constructor/controller callbacks to the stock runtime config."""
import json,sys
from pathlib import Path
p=Path(sys.argv[1]);e=Path(__file__).with_name('evidence')/'v49-overlay-manifest.json';rows=json.loads(e.read_text())['overlays'];sites=set()
for row in rows.values():
 sites.add(int(row['controller'],16));sites.update(int(x['entry'],16) for x in row['constructor_candidates'])
lines=p.read_text().splitlines(keepends=True);ix=[i for i,v in enumerate(lines) if v.startswith('mod_function_entry_funcs = [')]
if len(ix)!=1:raise SystemExit('missing original framework function-entry config')
i=ix[0];current=json.loads(lines[i].split('=',1)[1]);current_int={int(x,16) for x in current};lines[i]='mod_function_entry_funcs = '+json.dumps(current+[f'0x{x:08X}' for x in sorted(sites-current_int)])+'\n';p.write_text(''.join(lines))
