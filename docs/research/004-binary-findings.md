# Stage 004: verified binary findings

Reassembled three parts; independently computed SHA-256 matches provider: fbe948f0377674b9b2322b5679674d5d13ce36fc7a33738843bafdb63aeebc25. ISO9660 PVD valid. 1140 file entries. Analysis performed with a separate read-only Python parser; committed disc_audit.py not yet regression tested.

Boot: SLUS_002.54, LBA 217337, 81920 bytes, PS-X EXE, PC 0x8008db88, load 0x80080000, payload 0x13800, GP 0, header stack 0x801ffff0. SYSTEM.CNF stack 0x8001ff00.

20 additional PS-X EXE files: 11 numbered levels, 3 boss programs, credits, PIT2600, shell launcher, movie, shell, example V8DEMO. Most load at 0x80018000; launcher at 0x80010000. Overlapping addresses require separate executable contexts or proven shared-function deduplication. Two example DLL files have non-PS-X headers. Their format remains unknown.

Asset extension counts: TIM 492, BIN 122, PFT 117, PFA 93, ANM 87, SEP 37, MPH 21, VB 20, VH 20, PFM 17, XA 15, TEX 14, STR 14. Proprietary format semantics unverified. EXAMPLE directory suggests potentially useful sample assets; no source availability established.

Next: enumerate executable contexts and transitions, compare shared code, inspect asset headers, test recompiler support for executable switching. No original bytes committed.
