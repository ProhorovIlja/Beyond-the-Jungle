# Stage 087
Executed local scan of eleven PS-X EXE payloads via disc_reader. Reference windows: 22 aligned words starting at Level 01 addresses 0x8003365c and 0x80034604. Require exact equality except opcode 2 J destination relocation. First/complementary matches by level:
01 8003365c,800357a8 / 80034604,80035b68
02 80034520,8003651c / 800353bc,800368dc
03 80037df8,80039f50 / 80038dc4,8003a2f8
04 80039a58 / 80039e00
05 800375f0,800395f4 / 80038470,800399b4
06 80037e54,80039e8c / 80038d28,8003a24c
07 800375b8,80039774 / 80038538,80039b34
08 80036ec0,80038ed4 / 80037d48,80039294
09 800335dc,800355f0 / 80034474,800359b0
10 80035724,800376f4 / 800365a0,80037a9c
11 800350e8 / 80035490
20 matches per signature. Shared arithmetic verified, not caller semantics or rendering equivalence. Stage 086 note was not committed; reverify separately. No runtime tests in this stage.
