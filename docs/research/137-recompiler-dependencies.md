# Stage 137
Inspected pinned Alexbeav/psxrecomp b55dd4415 recompiler/CMakeLists.txt (blob 5ce4a55044572d51c31f8151338c3a1d24219d26), runtime/codegen_hash_sources.cmake (c2659ca713d0ba48763316c36ab766a9bb0be105), .gitmodules (6adc28bc0fa954314b351e9300f8fe78c3d69843).
CMake >=3.20, C++20. psxrecomp-game uses 13 explicitly listed translation units, fmt, Rabbitizer, toml11 and ELFIO include paths. PSXRECOMP_ENABLE_CHD=OFF avoids libchdr FetchContent for media CLI; BUILD_TESTING=OFF reduces test configuration but does not remove all test targets. Build only psxrecomp-game. Proposed commands (not executed):
```
cmake -S recompiler -B build-tools -G Ninja -DCMAKE_BUILD_TYPE=Release -DPSXRECOMP_ENABLE_CHD=OFF -DBUILD_TESTING=OFF
cmake --build build-tools --target psxrecomp-game --parallel 3
```
Canonical codegen hash includes additional emitter sources, runtime ABI headers and tools/compile_overlays.py. Do not stub or omit these files even if not directly linked. Preserve upstream tree and verify --codegen-hash. .gitmodules lists recomp-net and retcomm-rbengine; neither is a direct dependency of the inspected game emitter target. Full configure dependency closure not yet verified.
Public catalog https://github.com/alexbeavs-ps1-ports/psxrecomp-ports describes bare recompilations and untested public setup/play routes. https://github.com/RetroPortingToolKit/psxrecomp describes background overlay compilation; prohibited for this project. No source downloaded to container, no build, no runtime test. Next determine archive acquisition route or explicit local checkout; retain original inputs privately. No automation created.
