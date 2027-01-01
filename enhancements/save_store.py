"""Crash-aware, two-generation storage for JSON-compatible add-on state.

Callers own the meaning of safe checkpoints and native save integration.
Cooperating processes use a nonblocking local filesystem lock. No workers,
network shares, background polling, or access to retail game save files.
"""
from contextlib import contextmanager
from pathlib import Path
import hashlib
import json
import os
import stat
import tempfile

MAX_BYTES = 2 * 1024 * 1024
MAX_REV = (1 << 63) - 1


class SaveError(RuntimeError):
    pass


class SaveBusy(SaveError):
    """A cooperating process holds the storage lock; retry explicitly."""


class UnsupportedSave(SaveError):
    """Verified envelope uses an unsupported schema; preserve both slots."""


class CommitUncertain(OSError):
    """Replacement completed but directory durability could not be verified."""


def canonical(value):
    return json.dumps(value, sort_keys=True, separators=(',', ':'), ensure_ascii=False,
                      allow_nan=False).encode('utf-8')


def encode(revision, state):
    if type(revision) is not int or not 1 <= revision <= MAX_REV or not isinstance(state, dict):
        raise SaveError('invalid revision or state')
    body = {'schema': 1, 'revision': revision, 'state': state}
    data = canonical({'body': body, 'sha256': hashlib.sha256(canonical(body)).hexdigest()})
    if len(data) > MAX_BYTES:
        raise SaveError('save exceeds size limit')
    return data


def _unique_pairs(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError('duplicate JSON key')
        result[key] = value
    return result


def _bad_constant(value):
    raise ValueError('nonfinite JSON constant: ' + value)


def _regular(path):
    """Detect missing separately from unreadable or unsafe paths."""
    try:
        info = path.lstat()
    except FileNotFoundError:
        return None
    except OSError as exc:
        raise SaveError('cannot inspect storage file') from exc
    if not stat.S_ISREG(info.st_mode):
        raise SaveError('storage entry is not a regular file')
    return info


def _open_regular(path, flags, mode=0o600):
    before = _regular(path)
    fd = os.open(path, flags | getattr(os, 'O_NOFOLLOW', 0) |
                 getattr(os, 'O_NONBLOCK', 0) | getattr(os, 'O_BINARY', 0), mode)
    try:
        after = os.fstat(fd)
        if not stat.S_ISREG(after.st_mode) or (before is not None and
                (before.st_dev, before.st_ino) != (after.st_dev, after.st_ino)):
            raise SaveError('storage file changed during open')
    except BaseException:
        os.close(fd)
        raise
    return fd


def read_slot(path):
    path = Path(path)
    if _regular(path) is None:
        return None
    # A missing file after lstat or any other I/O failure is NOT corruption.
    # Abort; never overwrite a generation we could not actually inspect.
    try:
        fd = _open_regular(path, os.O_RDONLY)
        with os.fdopen(fd, 'rb') as f:
            raw = f.read(MAX_BYTES + 1)
    except OSError as exc:
        raise SaveError('cannot read checkpoint; no changes made') from exc
    if len(raw) > MAX_BYTES:
        return None
    try:
        root = json.loads(raw, object_pairs_hook=_unique_pairs, parse_constant=_bad_constant)
        if not isinstance(root, dict) or set(root) != {'body', 'sha256'}:
            return None
        body = root['body']
        if not isinstance(body, dict) or hashlib.sha256(canonical(body)).hexdigest() != root['sha256']:
            return None
        if type(body.get('schema')) is not int:
            return None
        # A valid checksum establishes a structurally readable future envelope.
        # Fail closed even if another, supported generation exists.
        if body['schema'] != 1:
            raise UnsupportedSave('unsupported storage schema')
        if set(body) != {'schema', 'revision', 'state'}:
            return None
        rev = body['revision']
        if type(rev) is not int or not 1 <= rev <= MAX_REV or not isinstance(body['state'], dict):
            return None
        return body
    except (ValueError, UnicodeError, KeyError, TypeError, RecursionError, OverflowError):
        return None


@contextmanager
def _exclusive(path):
    """Persistent lock file: never unlink, since another process may hold it."""
    fd = _open_regular(path, os.O_CREAT | os.O_RDWR)
    try:
        try:
            if os.name == 'nt':
                import msvcrt
                os.lseek(fd, 0, os.SEEK_SET)
                msvcrt.locking(fd, msvcrt.LK_NBLCK, 1)
            elif os.name == 'posix':
                import fcntl
                fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
            else:
                raise SaveError('unsupported local locking platform')
        except OSError as exc:
            raise SaveBusy('save storage locked or lock unavailable') from exc
        yield
    finally:
        # Closing the descriptor releases the OS lock, even after a crash.
        os.close(fd)


class SaveStore:
    def __init__(self, path, validate_state=None):
        self.path = Path(path)
        self.validate_state = validate_state
        self.slots = tuple(self.path / f'checkpoint-{i}.json' for i in range(2))
        self.lock_path = self.path / '.checkpoint.lock'

    def _exists(self):
        try:
            info = self.path.lstat()
        except FileNotFoundError:
            return False
        except OSError as exc:
            raise SaveError('cannot inspect storage directory') from exc
        if not stat.S_ISDIR(info.st_mode):
            raise SaveError('storage root is not a directory')
        return True

    def _latest(self):
        valid = [(i, s) for i, p in enumerate(self.slots) if (s := read_slot(p)) is not None]
        if self.validate_state is not None:
            valid = [(i, s) for i, s in valid if self.validate_state(s['state'])]
        if not valid:
            if any(_regular(p) is not None for p in self.slots):
                raise SaveError('no valid generations; preserve damaged files')
            return None
        if len(valid) == 2 and valid[0][1]['revision'] == valid[1][1]['revision']:
            if canonical(valid[0][1]) != canonical(valid[1][1]):
                raise SaveError('conflicting generations')
        return max(valid, key=lambda x: x[1]['revision'])

    def load(self):
        if not self._exists():
            return None
        with _exclusive(self.lock_path):
            latest = self._latest()
            return latest[1] if latest else None

    def commit(self, state, expected_revision):
        if not isinstance(state, dict) or type(expected_revision) is not int:
            raise SaveError('invalid state or revision')
        if self.validate_state is not None and not self.validate_state(state):
            raise SaveError('invalid application state')
        self.path.mkdir(parents=True, exist_ok=True)
        self._exists()
        with _exclusive(self.lock_path):
            current = self._latest()
            rev = current[1]['revision'] if current else 0
            if expected_revision != rev or rev >= MAX_REV:
                raise SaveError('stale or exhausted revision')
            payload = encode(rev + 1, state)
            target = self.slots[1 - current[0] if current else 0]
            fd, tmp = tempfile.mkstemp(prefix='.checkpoint-', dir=self.path)
            try:
                with os.fdopen(fd, 'wb') as f:
                    f.write(payload)
                    f.flush()
                    os.fsync(f.fileno())
                os.replace(tmp, target)
                if os.name == 'posix':
                    try:
                        dfd = os.open(self.path, os.O_RDONLY | getattr(os, 'O_DIRECTORY', 0))
                        try:
                            os.fsync(dfd)
                        finally:
                            os.close(dfd)
                    except OSError as exc:
                        raise CommitUncertain('replacement completed; reload before retry') from exc
            finally:
                if os.path.exists(tmp):
                    os.unlink(tmp)
            return rev + 1
