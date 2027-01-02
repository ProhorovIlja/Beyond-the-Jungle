"""Read-only source proof of the original US shell's three boss passwords.
Use the game's actual password entry or stock scene loader for future broad
boss qualification instead of playing every intervening map. No game bytes,
modified save, or new password mechanism is produced.
"""
import argparse,hashlib,json
from pathlib import Path
from audit_overlay_anchors import exe_words
from audit_platform_fall_paths import op,rs,rt,imm,signed
def audit(path):
    base,data,w=exe_words(path);pc=lambda a:w[(a-base)//4]
    # The source compares a mutable password buffer with 13-byte entries;
    # after native strcmp succeeds original index + 3 is passed to the stock
    # shell scene selector. Validate this exact source layout.
    table=0x8005304c;compare=0x80025f78;load_call=0x80026004;loader=0x80020780
    assert (op(pc(compare)),op(pc(load_call)))==(3,3)
    assert ((pc(compare)&0x3ffffff)*4|0x80000000)==0x800506d4
    assert ((pc(load_call)&0x3ffffff)*4|0x80000000)==loader
    assert pc(load_call-16)==0x24620003 # original index + 3
    assert pc(load_call-8)==0x2405ffff and pc(load_call-4)==0x00003021
    def sha(address,n=32):return hashlib.sha256(data[address-base:address-base+n]).hexdigest()
    result=[]
    for i,arena,label in [(11,12,b'GEEHEISBIG'),(12,13,b'BIGWORMGUY'),(13,14,b'BESTFORLAST')]:
        addr=table+13*i
        assert data[addr-base:addr-base+13].split(b'\x00')[0]==label
        result.append({'arena':arena,'native_password_index':i,'original_scene_id':i+3,'source_entry_address':addr,'source_entry_sha256':sha(addr,13)})
    return {'scope':'US owned native shell password-route source proof only; not a runtime boss-entry or gameplay qualification.',
            'table_stride':13,'native_compare_call':compare,'native_compare_call_sha256':sha(compare),'native_loader_call':load_call,
            'native_loader_call_sha256':sha(load_call),'native_scene_select':loader,'native_scene_select_sha256':sha(loader),'boss_routes':result}
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--private-shell',type=Path,required=True);a=p.parse_args();print(json.dumps(audit(a.private_shell),indent=2))
