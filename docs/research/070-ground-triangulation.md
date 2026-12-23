# Stage 070
Executed on original disc with local disc_reader and ground_archive. For each cell i=z*17+x, compare A triangles (i,i+1,i+18),(i,i+18,i+17) and B (i,i+1,i+17),(i+1,i+18,i+17). Score sum over triangle corners of abs(dot(face cross product, stored candidate normal))/length(cross product). Tie threshold 1e-6. No degenerate cases observed. Level 04 excluded (no normals). Counts A/B/tie:
```
1 1029 677 7510
2 2849 2061 4306
3 5102 3557 557
5 3441 2565 3210
6 3276 2832 3108
7 3017 2067 4132
8 3418 2382 3416
9 2576 1731 4909
10 2668 2042 4506
11 1832 1247 6137
```
A wins more cells in every tested level. Absolute dot ignores orientation; score is heuristic, not proof of original topology. Next inspect attribute correlation and executable. No proprietary assets committed.
