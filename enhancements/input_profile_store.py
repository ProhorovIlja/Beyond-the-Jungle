"""Private host-menu binding and stick calibration settings, not native keybinds.ini."""
from dataclasses import asdict, dataclass
import base64
import binascii
from pathlib import Path
import re
from save_store import SaveError, SaveStore


class IncompatibleInput(SaveError):
    pass


def inspect(raw):
    if type(raw) is not bytes or len(raw) < 5 or raw[:3] != b'EIP':
        raise SaveError('invalid input profile')
    if raw[3] != 1:
        raise IncompatibleInput('unknown input profile version')
    if raw[4] > 72 or len(raw) != 5 + raw[4]*4:
        raise SaveError('invalid input profile length')
    seen = set()
    actions = {}
    prior = -1
    for i in range(5, len(raw), 4):
        action, kind, low, high = raw[i:i+4]
        code = low | high << 8
        valid = ((kind == 0 and 1 <= code <= 511) or
                 (kind == 1 and 1 <= code <= 5) or
                 (kind == 2 and 0 <= code <= 15) or
                 (kind == 3 and 0 <= code <= 7))
        if action > 8 or action < prior or not valid or (kind, code) in seen:
            raise SaveError('invalid or conflicting input binding')
        prior = action
        seen.add((kind, code))
        items = actions.setdefault(action, [])
        items.append(kind)
        if len(items) > 8:
            raise SaveError('too many alternative bindings')
    for action in range(6):
        items = actions.get(action, [])
        if not any(k < 2 for k in items) or not any(k >= 2 for k in items):
            raise SaveError('essential menu action requires desktop and controller')
    return raw


@dataclass(frozen=True)
class Calibration:
    # Integers in percent, explicit and stable across languages.
    left_deadzone: int = 20
    right_deadzone: int = 20
    enter: int = 60
    exit: int = 40
    trigger_enter: int = 60
    trigger_exit: int = 40

    def __post_init__(self):
        if (any(type(v) is not int for v in asdict(self).values()) or
                not 0 <= self.left_deadzone <= 80 or not 0 <= self.right_deadzone <= 80 or
                not 0 <= self.exit < self.enter <= 100 or
                not 0 <= self.trigger_exit < self.trigger_enter <= 100):
            raise SaveError('invalid calibration')


class InputStore:
    def __init__(self, root, profile_id):
        if not isinstance(profile_id, str) or not re.fullmatch('[0-9a-f]{32}', profile_id):
            raise SaveError('invalid profile ID')
        self.profile_id = profile_id
        self.store = SaveStore(Path(root)/'input-v1'/profile_id, validate_state=self._valid_state)

    def _decode(self, state):
        if type(state.get('schema')) is not int:
            raise SaveError('invalid input schema')
        if state['schema'] != 1:
            raise IncompatibleInput('unknown input schema')
        if set(state) != {'schema', 'profile', 'bindings', 'calibration'}:
            raise SaveError('invalid input fields')
        profile = state['profile']
        if not isinstance(profile, str) or not re.fullmatch('[0-9a-f]{32}', profile):
            raise SaveError('invalid profile ID')
        if profile != self.profile_id:
            raise IncompatibleInput('profile mismatch')
        encoded = state['bindings']
        if not isinstance(encoded, str) or len(encoded) > 392:
            raise SaveError('invalid binding encoding')
        try:
            raw = base64.b64decode(encoded, validate=True)
        except (ValueError, binascii.Error) as exc:
            raise SaveError('invalid binding base64') from exc
        if base64.b64encode(raw).decode('ascii') != encoded:
            raise SaveError('noncanonical binding encoding')
        inspect(raw)
        fields = state['calibration']
        if not isinstance(fields, dict) or set(fields) != set(asdict(Calibration())):
            raise SaveError('invalid calibration fields')
        return raw, Calibration(**fields)

    def _valid_state(self, state):
        try:
            self._decode(state)
            return True
        except IncompatibleInput:
            return True
        except SaveError:
            return False

    def load(self):
        record = self.store.load()
        return (record['revision'], *self._decode(record['state'])) if record else None

    def apply(self, raw, calibration, expected):
        inspect(raw)
        if not isinstance(calibration, Calibration) or type(expected) is not int or expected < 0:
            raise SaveError('invalid calibration or generation')
        current = self.load()
        if expected != (current[0] if current else 0):
            raise SaveError('stale input profile generation')
        if current and current[1:] == (raw, calibration):
            return expected
        return self.store.commit({'schema': 1, 'profile': self.profile_id,
                                  'bindings': base64.b64encode(raw).decode('ascii'),
                                  'calibration': asdict(calibration)}, expected)
