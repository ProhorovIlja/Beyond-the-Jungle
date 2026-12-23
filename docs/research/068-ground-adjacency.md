# Stage 068 — Terrain adjacency
Executed against original disc using local disc_reader and ground_archive. Compared field 1 of 17 boundary vertices for each of 60 adjacent pairs in a candidate 6x6 grid. Row-major: consecutive blocks compare right/left columns; stride-six blocks compare bottom/top rows. Transposed swaps these edge choices. No reversal or coordinate transform tested.

Level, row-major matching samples, transposed matching samples (1020 samples each):
```
1 971 786
2 967 347
3 901 42
4 777 144
5 940 279
6 956 83
7 954 352
8 904 279
9 959 362
10 958 474
11 840 550
```
Row-major wins in every level. Evidence supports candidate adjacency, not absolute origin, axis signs, topology or welding. Preserve mismatched boundaries until engine semantics are established. No proprietary assets committed.
