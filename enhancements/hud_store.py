"""Private per-user HUD preferences. No native settings edits or telemetry logs."""
import base64
import binascii
from pathlib import Path
import re
from save_store import SaveError, SaveStore


class IncompatibleHud(SaveError):
    pass


def inspect(raw):
    if type(raw) is not bytes or len(raw) != 7 or raw[:3] != b'EHD':
        raise SaveError('invalid HUD preferences')
    if raw[3] != 1:
        raise IncompatibleHud('unknown HUD preference version')
    if raw[4] > 4 or not 75 <= raw[5] <= 200 or raw[6] & ~63:
        raise SaveError('invalid HUD settings')
    return raw


class HudStore:
    """Single writer, explicit apply, two generations, no persistent telemetry."""
    def __init__(self, root, profile_id):
        if not isinstance(profile_id,str) or not re.fullmatch('[0-9a-f]{32}',profile_id):
            raise SaveError('invalid HUD profile ID')
        self.profile_id=profile_id
        self.store=SaveStore(Path(root)/'hud-v1'/profile_id,validate_state=self._valid_state)

    def _decode(self,state):
        if type(state.get('schema')) is not int:
            raise SaveError('invalid HUD schema')
        if state['schema']!=1:
            raise IncompatibleHud('unsupported HUD schema')
        if set(state)!={'schema','profile','settings'}:
            raise SaveError('invalid HUD fields')
        profile=state['profile']
        if not isinstance(profile,str) or not re.fullmatch('[0-9a-f]{32}',profile):
            raise SaveError('invalid HUD profile')
        if profile!=self.profile_id:
            raise IncompatibleHud('profile mismatch')
        encoded=state['settings']
        if not isinstance(encoded,str) or len(encoded)>12:
            raise SaveError('invalid HUD encoding')
        try:
            raw=base64.b64decode(encoded,validate=True)
        except (ValueError,binascii.Error) as exc:
            raise SaveError('invalid HUD base64') from exc
        if base64.b64encode(raw).decode('ascii')!=encoded:
            raise SaveError('noncanonical HUD bytes')
        return inspect(raw)

    def _valid_state(self,state):
        try:
            self._decode(state);return True
        except IncompatibleHud:
            return True # intact incompatible generation is not corruption
        except SaveError:
            return False

    def load(self):
        record=self.store.load()
        return (record['revision'],self._decode(record['state'])) if record else None

    def apply(self,raw,expected):
        inspect(raw)
        if type(expected) is not int or expected<0:
            raise SaveError('invalid generation')
        current=self.load()
        if expected!=(current[0] if current else 0):
            raise SaveError('stale HUD generation')
        if current and current[1]==raw:return expected
        return self.store.commit({'schema':1,'profile':self.profile_id,
                                  'settings':base64.b64encode(raw).decode('ascii')},expected)
