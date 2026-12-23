# Stage 064
Executed local scene_manifest.prepare_scene(image, level, destination), test_export_integrity.validate and scene_instances.split_meshes on all 11 levels. For each separated OBJ, checked every face vertex and UV index against local preceding records; asserted total separated faces equals combined face count; asserted manifest geometry availability equals generated mesh ID membership. Results (level, placements, available, meshes, faces):
```
1 166 166 68 1452
2 563 506 112 2345
3 626 626 127 3176
4 506 506 108 2738
5 542 542 113 2868
6 456 456 109 2760
7 416 415 111 2701
8 745 745 128 3141
9 455 455 114 2688
10 341 337 97 2860
11 298 272 74 1852
```
All assertions passed. Temporary output removed. Local modules used, not a fresh repository checkout or exact Stage 061 CLI. Godot not available on PATH. No visual verification or proprietary assets committed.
