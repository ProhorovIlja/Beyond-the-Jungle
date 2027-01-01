# E13 — save durability and concurrent access (parallel non-coop work)

This branch is based on enhancements-foundation E12, not on the active
native-coop-integration branch. It changes only the generic private storage
layer and its tests; the game executable, original assets, runtime, native save
format and co-op integration are not modified.

## Changes
- Distinguish invalid data from I/O failures. An unreadable or inaccessible
  slot causes load/commit to fail closed, even when the other slot is intact.
  Never overwrite a slot that could not be inspected.
- Reject symlinks/nonregular checkpoint entries and storage roots (including
  FIFOs). Open with O_NOFOLLOW on platforms providing it; verify opened file
  identity against the inspected file where available. Root and ancestors
  must be trusted private local directories; not a sandbox against malicious
  filesystem races or Windows reparse points.
- Reject duplicate JSON keys, nonfinite constants and ambiguous envelope
  shapes. Preserve verified envelopes with unknown schema; no automatic
  downgrade/rollback over a potentially newer save format.
- Persistent OS-managed lock file per store: nonblocking exclusive flock on
  POSIX, one-byte nonblocking msvcrt lock on Windows. The same lock covers
  generation selection, compare-and-swap and replacement; cooperating readers
  also acquire it. No waiting loop, background workers, stale lock deletion
  or time-based lock stealing. A crash releases the descriptor lock; the lock
  file remains intentionally. Old clients not using this lock must not write
  concurrently. Network/cloud-mounted storage is not supported.
- Distinguish a successful replace followed by failed directory fsync
  (CommitUncertain, an OSError subtype) from a failed replacement. Reopen
  and validate before retry. Previous two-slot storage format remains schema 1.
- Empty read does not create a directory. Lock contention surfaces SaveBusy
  (SaveError subtype); caller must preserve the pending save, not report it
  successful.

## Verification

Run from the root of the enhancements source tree:
```sh
python3 -m unittest discover -s enhancements/tests -q
```

This turn restored the relevant dependencies and ran 58 tests covering
save, campaign, appearance, HUD and audio persistence, including nine added
durability tests. Linux tests include two actual independent child processes
racing for the same generation, lock release after process termination,
injected read/flush failures, schema preservation, strict parsing and symlink/
FIFO rejection. No Windows execution or power-loss experiment was performed.
The existing file fsync and POSIX directory fsync are retained; newly created
ancestor directories are not separately fsynced. Windows file replacement is
not a proof of power-loss durability. Before shipping, test the actual target
filesystem, Windows lock behavior, interruption recovery and native save
integration. No guarantee for non-cooperating writers.

## References
- [Python msvcrt.locking](https://docs.python.org/3/library/msvcrt.html#msvcrt.locking)
- [Python fcntl.flock](https://docs.python.org/3/library/fcntl.html#fcntl.flock)
- [Python os.replace](https://docs.python.org/3/library/os.html#os.replace)
- [Python os.fsync](https://docs.python.org/3/library/os.html#os.fsync)
