# Stage 316 — Level 01 animation dispatcher

Actual local inspection of st294/disasm.txt and payload.bin (base 0x80018000). At 0x8002cc80 loads GP+0x1d0; 0x8002cc88 branches if zero, otherwise 0x8002cc90 clears GP+0x23c. At 0x8002cc94 clears GP+0x29c. Unsigned bound 57 at 0x8002cc98, out-of-range branch to 0x80032c2c. Table base 0x80019b20, indirect jump at 0x8002ccb4. Extracted 57 little-endian words directly from payload. Handler groups (hex address: decimal IDs):

```
8002ccbc: 0
8002e1f8: 1
8002d810: 2,3,35,54
800320a4: 4,30
8002fb34: 5,46
80031d5c: 6
8002e1a8: 7
8002f3a8: 8,9,52
80032c2c: 10,11,12,15,19,20,24,26,27,42,43,44,47,48,55
8003178c: 13
8002fb64: 14
8003031c: 16
8002d4e8: 17
8002ebec: 18
80030284: 21
80031dd4: 22
80031f38: 23
80031c64: 25
80032458: 28,37
80032c68: 29
80031e70: 31
800302e0: 32
800320fc: 33
80032194: 34
800316f8: 36
8002e6d4: 38
80032418: 39
800319e8: 40
800321dc: 41
80030fac: 45
8002e0c8: 49
80030928: 50
8002ed24: 51
8002e16c: 53
80032000: 56
```

State zero alone enters the variation branch documented in Stage 313. GP+0x2e8 increments at 0x80020484 when global frame increment is nonzero; other writes exist, including reset at 0x80023298. Static analysis only, no gameplay labels or runtime equivalence established. No proprietary assets committed.
