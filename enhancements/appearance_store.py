"""Private per-profile cosmetic sidecar. No native game files or network writes."""
import base64
import binascii
from pathlib import Path
import re
from save_store import SaveError, SaveStore


def valid_id(value, size):
    return isinstance(value, str) and re.fullmatch('[0-9a-f]{%d}' % size, value) is not None


def inspect(raw):
    """EAP v1 envelope and data invariants, matching the C++ codec."""
    if type(raw) is not bytes or not 6 <= len(raw) <= 123:
        raise SaveError('invalid color profile size')
    if raw[:4] != b'EAP\x01' or raw[4] & 0x80 or raw[5] > 32:
        raise SaveError('unsupported or invalid color profile')
    # Python 3.10+ int.bit_count.
    first = 6 + 3 * raw[4].bit_count()
    if len(raw) != first + raw[5]*3:
        raise SaveError('invalid color profile length')
    favorites = [raw[i:i+3] for i in range(first,len(raw),3)]
    if len(set(favorites)) != len(favorites):
        raise SaveError('duplicate colors in favorites')
    return raw


class IncompatibleAppearance(SaveError):
    pass


class AppearanceStore:
    """One local writer; explicit apply only. Never mix with campaign progress.

    material_schema is an integration-supplied digest identifying the verified
    slot meaning, not actual material data or a credential.
    """
    def __init__(self, root, profile_id, material_schema):
        if not valid_id(profile_id,32) or not valid_id(material_schema,64):
            raise SaveError('invalid profile identity')
        self.profile_id=profile_id
        self.material_schema=material_schema
        self.store=SaveStore(Path(root)/'appearance-v1'/profile_id,
                             validate_state=self._valid_state)

    def _decode(self,state):
        if type(state.get('schema')) is not int:
            raise SaveError('invalid appearance schema')
        if state['schema']!=1:
            raise IncompatibleAppearance('unknown appearance schema')
        if set(state)!={'schema','profile','material_schema','payload'}:
            raise SaveError('invalid appearance fields')
        if not valid_id(state['profile'],32) or not valid_id(state['material_schema'],64):
            raise SaveError('invalid appearance identity')
        if state['profile']!=self.profile_id or state['material_schema']!=self.material_schema:
            raise IncompatibleAppearance('profile/material schema mismatch')
        encoded=state['payload']
        if not isinstance(encoded,str) or len(encoded)>164:
            raise SaveError('invalid appearance encoding')
        try:
            raw=base64.b64decode(encoded,validate=True)
        except (ValueError,binascii.Error) as exc:
            raise SaveError('invalid appearance base64') from exc
        if base64.b64encode(raw).decode('ascii')!=encoded:
            raise SaveError('noncanonical appearance bytes')
        if raw[:3]==b'EAP' and len(raw)>=4 and raw[3]!=1:
            raise IncompatibleAppearance('unknown payload version')
        return inspect(raw)

    def _valid_state(self,state):
        try:
            self._decode(state);return True
        except IncompatibleAppearance:
            return True # intact newer generation blocks incompatible rollback
        except SaveError:
            return False

    def load(self):
        result=self.store.load()
        if result is None:return None
        return result['revision'],self._decode(result['state'])

    def apply(self,raw,expected_revision):
        inspect(raw)
        if type(expected_revision) is not int or expected_revision<0:
            raise SaveError('invalid generation')
        current=self.load()
        if expected_revision!=(current[0] if current else 0):
            raise SaveError('stale appearance generation')
        if current and current[1]==raw:return current[0]
        return self.store.commit({'schema':1,'profile':self.profile_id,
                                  'material_schema':self.material_schema,
                                  'payload':base64.b64encode(raw).decode('ascii')},expected_revision)
