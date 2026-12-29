# Stage 317 — Input edge tracking and state 1

Inspected actual local st294/disasm.txt. At 0x800204d4–0x800204e8 GP+0x7e0 is copied to GP+0x688 before calling 0x8004e9e4. At 0x800204f0–0x8002050c the new word is loaded, XORed with the snapshot, ANDed with the new word, masked to 16 bits and stored at GP+0x704. At 0x80020510 and 0x80020534 the new low 16 bits are stored at GP+0x620. This supports held and rising-edge semantics; physical button mapping not established.

At 0x8001e918–0x8001e960 and 0x8004ec04–0x8004ec3c, GP+0x18 points to a structure whose unsigned halfwords at offsets 0x1a8, 0x1a6, 0x1ac, 0x1aa are copied to GP+0xdc, 0xe0, 0xe4, 0xe8 respectively. These are configurable mask candidates. State zero tests held & mask e4 at 0x8002cd94–0x8002cda4, pressed & mask e8 at 0x8002cdac–0x8002cdbc, then pressed & mask dc at 0x8002ce44–0x8002ce50. Do not assign physical button labels yet.

State 1 handler 0x8002e1f8–0x8002e27c adds global frame increment to GP+0x1cc, compares signed against 9, and on completion resets frame, adds (78 * sine(heading)) >> 12 to component position +0x18, calls cosine, sets GP+0x1d0 to 49 and GP+0x2b4 and +0x2b8 to 1, then jumps to shared continuation 0x80031f04. Heading loaded from GP+0x1b8. Remaining continuation and gameplay meaning unresolved. Static analysis only; no runtime tests or behavior changes.
