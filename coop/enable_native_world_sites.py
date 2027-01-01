"""Append guarded original pickup-region and checkpoint hook sites."""
import sys
from pathlib import Path
p=Path(sys.argv[1]);s=p.read_text()
sites=("0x80021FC4","0x80021FFC","0x8004518C","0x8004566C","0x8004567C","0x80045780","0x800457A0")
lines=s.splitlines(keepends=True);ix=[i for i,v in enumerate(lines) if v.startswith("mod_instruction_sites = [")]
if len(ix)!=1:raise SystemExit("missing native hook configuration")
i=ix[0]
if not lines[i].rstrip().endswith("]") or any(a in lines[i] for a in sites):raise SystemExit("unexpected hook configuration")
lines[i]=lines[i].rstrip()[:-1]+", "+", ".join('"'+x+'"' for x in sites)+"]\n"
p.write_text("".join(lines))
