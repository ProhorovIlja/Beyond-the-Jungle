"""Read-only, bounded random access over byte-split raw disc images."""
from bisect import bisect_right
from contextlib import ExitStack
import hashlib
import os
from pathlib import Path
import stat

SECTOR_BYTES = 2352
PAYLOAD_BYTES = 2048
MAX_READ = 64 * 1024 * 1024

class RawDisc:
    """Treat ordered regular files as a virtual contiguous byte stream.

    Sector boundaries need not coincide with fragment boundaries. Files remain
    open for the life of the reader. No concatenated image is created.
    """
    def __init__(self, paths: list[Path]):
        if not paths:
            raise ValueError("At least one image file is required")
        self._stack = ExitStack()
        self._files = []
        self._starts = []
        self._stats = []
        self.size = 0
        try:
            identities = set()
            for path in paths:
                stream = self._stack.enter_context(path.open("rb"))
                info = os.fstat(stream.fileno())
                identity = (info.st_dev, info.st_ino)
                if not stat.S_ISREG(info.st_mode) or info.st_size <= 0 or identity in identities:
                    raise ValueError("Inputs must be unique nonempty regular files")
                identities.add(identity)
                self._files.append(stream)
                self._starts.append(self.size)
                self._stats.append(info)
                self.size += info.st_size
            if self.size % SECTOR_BYTES:
                raise ValueError("Not a whole raw 2352-byte sector image")
            self.sectors = self.size // SECTOR_BYTES
        except BaseException:
            self._stack.close()
            raise

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self._stack.close()

    def verify_unchanged(self):
        for stream, original in zip(self._files, self._stats):
            now = os.fstat(stream.fileno())
            if (now.st_size, now.st_mtime_ns, now.st_ctime_ns) != (
                    original.st_size, original.st_mtime_ns, original.st_ctime_ns):
                raise ValueError("Image fragment changed while open")

    def read_at(self, offset: int, length: int) -> bytes:
        if offset < 0 or length < 0 or length > MAX_READ or offset > self.size or length > self.size-offset:
            raise ValueError("Read outside image or exceeds bounded read limit")
        result = bytearray()
        while length:
            index = bisect_right(self._starts, offset) - 1
            local = offset - self._starts[index]
            count = min(length, self._stats[index].st_size-local)
            stream = self._files[index]
            stream.seek(local)
            data = stream.read(count)
            if len(data) != count:
                raise ValueError("Truncated fragment during read")
            result.extend(data)
            offset += count
            length -= count
        return bytes(result)

    def sector_payload(self, lba: int) -> bytes:
        if not 0 <= lba < self.sectors:
            raise ValueError("Sector outside image")
        raw = self.read_at(lba*SECTOR_BYTES, SECTOR_BYTES)
        if (raw[:12] != b"\x00" + b"\xff"*10 + b"\x00" or raw[15] != 2
                or raw[16:20] != raw[20:24] or raw[18] & 32):
            raise ValueError(f"Unsupported data sector {lba}")
        return raw[24:24+PAYLOAD_BYTES]

    def sha256(self) -> str:
        digest = hashlib.sha256()
        for offset in range(0, self.size, 4*1024*1024):
            digest.update(self.read_at(offset, min(4*1024*1024, self.size-offset)))
        self.verify_unchanged()
        return digest.hexdigest()
