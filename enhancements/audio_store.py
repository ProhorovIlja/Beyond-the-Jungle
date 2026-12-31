"""Private per-user audio preferences, no audio files or paths in the records."""
import base64
import binascii
from pathlib import Path
import re
from save_store import SaveError, SaveStore


class IncompatibleAudio(SaveError):
    pass


def inspect(raw):
    if type(raw) is not bytes or len(raw)!=11 or raw[:3]!=b'EAV':
        raise SaveError('invalid audio preferences')
    if raw[3]!=1:raise IncompatibleAudio('unknown level codec')
    if any(v>100 for v in raw[4:]):raise SaveError('invalid audio gains')
    return raw


class AudioStore:
    def __init__(self,root,profile_id):
        if not isinstance(profile_id,str) or not re.fullmatch('[0-9a-f]{32}',profile_id):
            raise SaveError('invalid audio profile ID')
        self.profile_id=profile_id
        self.store=SaveStore(Path(root)/'audio-v1'/profile_id,validate_state=self._valid_state)

    def _decode(self,state):
        if type(state.get('schema')) is not int:raise SaveError('invalid audio schema')
        if state['schema']!=1:raise IncompatibleAudio('unknown audio schema')
        if set(state)!={'schema','profile','levels','repeat','shuffle'}:raise SaveError('invalid audio fields')
        profile=state['profile']
        if not isinstance(profile,str) or not re.fullmatch('[0-9a-f]{32}',profile):raise SaveError('invalid audio profile')
        if profile!=self.profile_id:raise IncompatibleAudio('profile mismatch')
        encoded=state['levels']
        if not isinstance(encoded,str) or len(encoded)>16:raise SaveError('invalid audio encoding')
        try:raw=base64.b64decode(encoded,validate=True)
        except (ValueError,binascii.Error) as exc:raise SaveError('invalid audio base64') from exc
        if base64.b64encode(raw).decode('ascii')!=encoded:raise SaveError('noncanonical level bytes')
        repeat,shuffle=state['repeat'],state['shuffle']
        if type(repeat) is not int or repeat not in (0,1,2) or type(shuffle) is not bool:raise SaveError('invalid playback settings')
        return inspect(raw),repeat,shuffle

    def _valid_state(self,state):
        try:self._decode(state);return True
        except IncompatibleAudio:return True
        except SaveError:return False

    def load(self):
        record=self.store.load()
        return (record['revision'],*self._decode(record['state'])) if record else None

    def apply(self,raw,repeat,shuffle,expected):
        inspect(raw)
        if type(expected) is not int or expected<0 or type(repeat) is not int or repeat not in (0,1,2) or type(shuffle) is not bool:raise SaveError('invalid playback preference')
        current=self.load()
        if expected!=(current[0] if current else 0):raise SaveError('stale audio generation')
        if current and current[1:]==(raw,repeat,shuffle):return expected
        return self.store.commit({'schema':1,'profile':self.profile_id,'levels':base64.b64encode(raw).decode('ascii'),
                                  'repeat':repeat,'shuffle':shuffle},expected)
