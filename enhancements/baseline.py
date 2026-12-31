"""Read-only inventory of explicitly selected files in an existing installation.

No disc extraction, no game launch, no network calls. Reports relative names,
byte sizes and hashes only. Output is written only if the caller redirects it.
"""
import argparse
import hashlib
import json
from pathlib import Path
import sys


def inventory(root, files):
    root = Path(root).resolve(strict=True)
    if not root.is_dir():
        raise ValueError('root must be a directory')
    results = {}
    for name in files:
        rel = Path(name)
        if rel.is_absolute() or '..' in rel.parts:
            raise ValueError('file must be relative to root')
        path = (root / rel).resolve(strict=True)
        if not path.is_relative_to(root) or not path.is_file():
            raise ValueError('file outside root or not regular')
        key = rel.as_posix()
        if key in results:
            raise ValueError('duplicate file')
        sha = hashlib.sha256()
        with path.open('rb') as stream:
            before = path.stat()
            total = 0
            while chunk := stream.read(1024 * 1024):
                sha.update(chunk)
                total += len(chunk)
            after = path.stat()
        if (before.st_size != total or after.st_size != total or
                before.st_mtime_ns != after.st_mtime_ns or before.st_ino != after.st_ino):
            raise ValueError('file changed during hashing')
        results[key] = {'bytes': total, 'sha256': sha.hexdigest()}
    return {'schema': 1, 'files': results}


def compare(expected, actual):
    if expected.get('schema') != 1 or actual.get('schema') != 1:
        raise ValueError('unsupported manifest schema')
    a, b = expected['files'], actual['files']
    return {'missing': sorted(a.keys() - b.keys()), 'added': sorted(b.keys() - a.keys()),
            'changed': sorted(k for k in a.keys() & b.keys() if a[k] != b[k])}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--root', required=True)
    p.add_argument('--files', nargs='+', required=True)
    p.add_argument('--compare', type=Path)
    args = p.parse_args()
    try:
        result = inventory(args.root, args.files)
        if args.compare:
            delta = compare(json.loads(args.compare.read_text(encoding='utf-8-sig')), result)
            print(json.dumps(delta, indent=2))
            return int(any(delta.values()))
        print(json.dumps(result, indent=2, ensure_ascii=True))
        return 0
    except (OSError, ValueError, KeyError, TypeError) as e:
        print(f'BASELINE_ERROR: {type(e).__name__}', file=sys.stderr)
        return 2

if __name__ == '__main__':
    raise SystemExit(main())
