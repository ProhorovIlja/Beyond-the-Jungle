# Stage 318 — Controller configuration initialization

Directly inspected local Level 01 disassembly st294/disasm.txt. Routine 0x80056354 loads configuration pointer GP+0x420 and stores halfwords: 0x1a6=8 (5635c), 0x1ac=32 (56364), 0x1a8=64 (5636c), 0x1aa=128 (56374), 0x1ae=16 (5637c), 0x1b0=0 (56384), 0x1b2=4 (5638c, return delay slot). Second sequence 0x800564dc–0x80056538 writes the same values. Combined with Stage 317 mapping, GP+0xdc=64, +0xe0=8, +0xe4=32, +0xe8=128 when initialized values are transferred. Pointer identity GP+0x420 versus GP+0x18 is not yet traced, so this runtime mapping is conditional.

At 0x80056fd4–0x80057030 these seven configuration halfwords are copied to destination offsets 0xea,0xec,0xee,0xf0,0xf2,0xf4,0xf6 respectively. Offset 0xf0 is written twice. No physical button labels inferred; internal encoding and initialization call sites remain to be traced. Static inspection only, no runtime tests or changes to gameplay.
