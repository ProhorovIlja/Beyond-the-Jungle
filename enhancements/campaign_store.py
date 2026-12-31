"""One trusted local writer for generic two-seat progress. No guest-memory saves.

The caller supplies a full E03 snapshot semantic validator from its authorized
host. Wire CRC and storage SHA-256 are integrity checks, not authentication.
No network access, background workers or writes to native game save paths.
"""
from dataclasses import asdict, dataclass
import base64
import binascii
import hashlib
from pathlib import Path
import re
import struct
import zlib

from save_store import SaveError, SaveStore

_MAGIC = 0x31534e45
_MAX_PACKET = 100028
_REASONS = frozenset(('manual', 'checkpoint', 'level_transition', 'session_end'))


def _hex(value, length):
    return isinstance(value, str) and re.fullmatch('[0-9a-f]{%d}' % length, value) is not None


@dataclass(frozen=True)
class Identity:
    # Content digest is supplied locally, never the content itself.
    campaign: str
    build: str
    content: str
    rules: str
    seat0: str
    seat1: str

    def __post_init__(self):
        if (not all(_hex(v, 32) for v in (self.campaign, self.seat0, self.seat1))
                or self.seat0 == self.seat1
                or not all(_hex(v, 64) for v in (self.build, self.content, self.rules))):
            raise SaveError('invalid campaign identity')


@dataclass(frozen=True)
class Packet:
    epoch: int
    revision: int
    raw: bytes

    @property
    def digest(self):
        return hashlib.sha256(self.raw).hexdigest()


def inspect_packet(raw):
    """Bounded envelope validation; caller must also validate the rule payload."""
    if type(raw) is not bytes or not 28 <= len(raw) <= _MAX_PACKET:
        raise SaveError('snapshot length invalid')
    magic, epoch, revision, size = struct.unpack_from('<IQQI', raw)
    crc, = struct.unpack_from('<I', raw, len(raw)-4)
    if (magic != _MAGIC or not epoch or size != len(raw)-28
            or crc != zlib.crc32(raw[:-4])):
        raise SaveError('snapshot envelope invalid')
    return Packet(epoch, revision, raw)


@dataclass(frozen=True)
class Saved:
    generation: int
    identity: Identity
    level: str
    reason: str
    packet: Packet


class CampaignStore:
    """Single writer/CAS; use only a private add-on storage root.

    Schema/identity mismatches are NOT corruptions. Never silently fall back
    from a valid but incompatible generation to compatible older progress.
    The host must provide a deterministic full snapshot validator.
    """
    def __init__(self, root, identity, validate_snapshot):
        if not isinstance(identity, Identity) or not callable(validate_snapshot):
            raise SaveError('identity and semantic validator required')
        self.identity = identity
        self.validate_snapshot = validate_snapshot
        self.store = SaveStore(Path(root) / 'coop-v1' / identity.campaign,
                               validate_state=self._valid_state)

    @staticmethod
    def _level_valid(level):
        return isinstance(level, str) and re.fullmatch(r'[A-Za-z0-9_-]{1,64}', level) is not None

    def _decode(self, state):
        if type(state.get('schema')) is not int:
            raise SaveError('invalid campaign schema')
        if state['schema'] != 1:
            # Unknown formats are preserved and stop load, not a rollback.
            raise IncompatibleSave('unsupported campaign schema')
        if set(state) != {'schema', 'identity', 'level', 'reason', 'packet'}:
            raise SaveError('invalid save fields')
        try:
            identity = Identity(**state['identity'])
        except (TypeError, KeyError) as exc:
            raise SaveError('invalid saved identity') from exc
        if not self._level_valid(state['level']) or not isinstance(state['reason'], str) or state['reason'] not in _REASONS:
            raise SaveError('invalid checkpoint metadata')
        encoded = state['packet']
        if not isinstance(encoded, str) or len(encoded) > ((_MAX_PACKET+2)//3)*4:
            raise SaveError('invalid encoded snapshot')
        try:
            raw = base64.b64decode(encoded, validate=True)
        except (ValueError, binascii.Error) as exc:
            raise SaveError('invalid base64 snapshot') from exc
        if base64.b64encode(raw).decode('ascii') != encoded:
            raise SaveError('noncanonical snapshot encoding')
        packet = inspect_packet(raw)
        # Compare identity before invoking a version-specific payload decoder.
        if identity != self.identity:
            raise IncompatibleSave('campaign/build/content/rules/seat mismatch')
        if not self.validate_snapshot(raw):
            raise SaveError('invalid snapshot semantics')
        return identity, state['level'], state['reason'], packet

    def _valid_state(self, state):
        try:
            self._decode(state)
            return True
        except IncompatibleSave:
            # Preserve the generation in ordering; load checks compatibility.
            return True
        except SaveError:
            return False

    def load(self):
        body = self.store.load()
        if body is None:
            return None
        return Saved(body['revision'], *self._decode(body['state']))

    def commit(self, raw, *, level, reason, expected_generation, resume_from=None):
        """Persist only a host-authorized, coherent safe-point snapshot.

        Epoch change requires matching preceding SHA256 and identical rule
        payload at revision zero (the E03 resume contract). Generation is
        storage ordering; packet revision is session ordering.
        """
        if not self._level_valid(level) or not isinstance(reason, str) or reason not in _REASONS:
            raise SaveError('invalid checkpoint metadata')
        if type(expected_generation) is not int or expected_generation < 0:
            raise SaveError('invalid storage generation')
        packet = inspect_packet(raw)
        if not self.validate_snapshot(raw):
            raise SaveError('invalid snapshot semantics')
        previous = self.load()
        if expected_generation != (previous.generation if previous else 0):
            raise SaveError('stale storage generation')
        if previous is None:
            if resume_from is not None:
                raise SaveError('resume requires existing save')
        elif packet.epoch == previous.packet.epoch:
            if resume_from is not None or packet.revision < previous.packet.revision:
                raise SaveError('invalid session revision')
            if packet.revision == previous.packet.revision:
                if packet.raw != previous.packet.raw or level != previous.level:
                    raise SaveError('conflicting session revision')
                return previous.generation
        else:
            if (resume_from != previous.packet.digest or packet.revision != 0
                    or packet.raw[24:-4] != previous.packet.raw[24:-4]
                    or level != previous.level):
                raise SaveError('unverified epoch transition')
        state = {'schema': 1, 'identity': asdict(self.identity), 'level': level,
                 'reason': reason, 'packet': base64.b64encode(raw).decode('ascii')}
        return self.store.commit(state, expected_generation)


class IncompatibleSave(SaveError):
    pass
