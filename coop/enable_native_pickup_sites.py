"""Append exact original Level01 pickup instruction hooks to disposable kit."""
import sys
from pathlib import Path
p=Path(sys.argv[1])
s=p.read_text()
sites=("0x80045060","0x80045814","0x80045970","0x80045ACC","0x80045920","0x80045A7C","0x80045BD8")
lines=s.splitlines(keepends=True)
indexes=[i for i,v in enumerate(lines) if v.startswith("mod_instruction_sites = [")]
if len(indexes)!=1:raise SystemExit("missing native hook configuration")
i=indexes[0]
if not lines[i].rstrip().endswith("]"):raise SystemExit("unexpected hook configuration")
if any(x in lines[i] for x in sites):raise SystemExit("existing pickup sites")
lines[i]=lines[i].rstrip()[:-1]+", "+", ".join('"'+x+'"' for x in sites)+"]\n"
p.write_text("".join(lines))
