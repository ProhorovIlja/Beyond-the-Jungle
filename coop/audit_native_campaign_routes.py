"""Read-only proof of all original playable shell scene routes.

The password text itself stays in the user-owned disc, not a new game
database. The stock loader admits 11 main levels and three boss arenas.
"""
import argparse,hashlib,json
from pathlib import Path
from audit_overlay_anchors import exe_words

def audit(shell):
    base,data,w=exe_words(shell)
    word=lambda pc:w[(pc-base)//4]
    def sha(pc,n=32):return hashlib.sha256(data[pc-base:pc-base+n]).hexdigest()
    table,loader=0x8005304c,0x80020780
    assert word(0x80025f78)==0x0c0141b5
    assert word(0x80026004)==0x0c0081e0
    assert word(0x80025ff4)==0x24620003
    assert word(0x80025ffc)==0x2405ffff and word(0x80026000)==0x00003021
    assert word(0x80025c0c)==word(0x8002df60)==0x0c0081e0
    rows=[]
    for i in range(14):
        addr=table+13*i
        original=data[addr-base:addr-base+13]
        text=original.split(b'\0')[0]
        if not text or not all(65<=c<=90 for c in text):raise ValueError('unexpected original native password table')
        rows.append(dict(level=i+1,kind='main' if i<11 else 'boss',native_scene=i+3,source_password_address=hex(addr),source_entry_sha256=sha(addr,13)))
    return dict(scope='Read-only actual original shell selection contract; runtime stage gameplay requires separate verification.',shell_loader=hex(loader),shell_loader_sha256=sha(loader),native_compare_call='0x80025f78',native_compare_sha256=sha(0x80025f78),native_password_loader_call='0x80026004',native_password_loader_sha256=sha(0x80026004),native_menu_loader_calls=[dict(pc=hex(pc),sha256=sha(pc))for pc in (0x80025c0c,0x8002df60)],playable_routes=rows)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--private-shell',type=Path,required=True);a=p.parse_args();print(json.dumps(audit(a.private_shell),indent=2))
