"""Single-writer, two-generation storage for JSON-compatible add-on state.

Does not read or replace a game's native saves; caller owns checkpoint adapters.
"""
from pathlib import Path
import hashlib
import json
import os
import tempfile

MAX_BYTES = 2 * 1024 * 1024
MAX_REV = (1 << 63) - 1

class SaveError(RuntimeError):
    pass

def canonical(value):
    return json.dumps(value, sort_keys=True, separators=(',', ':'), ensure_ascii=False,
                      allow_nan=False).encode('utf-8')

def encode(revision, state):
    body = {'schema': 1, 'revision': revision, 'state': state}
    data = canonical({'body': body, 'sha256': hashlib.sha256(canonical(body)).hexdigest()})
    if len(data) > MAX_BYTES:
        raise SaveError('save exceeds size limit')
    return data

def read_slot(path):
    try:
        with path.open('rb') as f:
            raw = f.read(MAX_BYTES + 1)
        if len(raw) > MAX_BYTES:
            return None
        root = json.loads(raw)
        body = root['body']
        rev = body['revision']
        if (type(body['schema']) is not int or body['schema'] != 1 or
            type(rev) is not int or not 1 <= rev <= MAX_REV or
            hashlib.sha256(canonical(body)).hexdigest() != root['sha256']):
            return None
        if not isinstance(body['state'], dict):
            return None
        return body
    except (OSError, ValueError, UnicodeError, KeyError, TypeError, RecursionError, OverflowError):
        return None

class SaveStore:
    def __init__(self, path, validate_state=None):
        self.path = Path(path)
        self.validate_state = validate_state
        self.slots = tuple(self.path / f'checkpoint-{i}.json' for i in range(2))

    def _latest(self):
        valid = [(i, s) for i, p in enumerate(self.slots) if (s := read_slot(p)) is not None]
        if self.validate_state is not None:
            valid = [(i, s) for i, s in valid if self.validate_state(s['state'])]
        if not valid:
            if any(p.exists() or p.is_symlink() for p in self.slots):
                raise SaveError('no valid generations; preserve damaged files')
            return None
        if len(valid) == 2 and valid[0][1]['revision'] == valid[1][1]['revision']:
            if canonical(valid[0][1]) != canonical(valid[1][1]):
                raise SaveError('conflicting generations')
        return max(valid, key=lambda x: x[1]['revision'])

    def load(self):
        latest = self._latest()
        return latest[1] if latest else None

    def commit(self, state, expected_revision):
        if not isinstance(state, dict) or type(expected_revision) is not int:
            raise SaveError('invalid state or revision')
        if self.validate_state is not None and not self.validate_state(state):
            raise SaveError('invalid application state')
        current = self._latest()
        rev = current[1]['revision'] if current else 0
        if expected_revision != rev or rev >= MAX_REV:
            raise SaveError('stale or exhausted revision')
        payload = encode(rev + 1, state)
        self.path.mkdir(parents=True, exist_ok=True)
        target = self.slots[1 - current[0] if current else 0]
        fd, tmp = tempfile.mkstemp(prefix='.checkpoint-', dir=self.path)
        try:
            with os.fdopen(fd, 'wb') as f:
                f.write(payload)
                f.flush()
                os.fsync(f.fileno())
            os.replace(tmp, target)
            if os.name == 'posix':
                dfd = os.open(self.path, os.O_RDONLY | getattr(os, 'O_DIRECTORY', 0))
                try:
                    os.fsync(dfd)
                finally:
                    os.close(dfd)
        finally:
            if os.path.exists(tmp):
                os.unlink(tmp)
        return rev + 1
