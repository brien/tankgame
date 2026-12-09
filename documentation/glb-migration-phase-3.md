# GLB migration: Phase 3 loader and packaging

Status: complete on local Linux and Emscripten. Phases 1 and 2 were already
complete when this work began; runtime consumers still use their original
geometry. See [the implementation plan](glb-migration-plan.md).

## Implementation and supported contract

[GlbLoader](../src/GlbLoader.h) provides `Load(filename)` and
`LoadMemory(bytes, size, assetName)`, returning CPU-side `Geometry` without an
OpenGL context. Rejections throw `std::runtime_error` containing the asset name.
The focused parser is unmodified, vendored cgltf v1.15 at commit
`360db1a95480fe102ae9c69b27c5d101167ff5ba`; its MIT license and provenance are in
[third_party/cgltf](../third_party/cgltf/README.md).

The intentionally narrow contract matches the offline exporter:

- GLB 2.0, exactly JSON then BIN chunks, one embedded buffer, one explicit default
  scene with one node, one mesh and one TRIANGLES primitive. Selection is
  structural, never inferred from names or silently taken from a larger scene.
- Node transforms must be baked. Explicit TRS/matrix properties, including
  identity values, are rejected. Local origins, units and vertex order are
  preserved; no centering, scaling, UV flipping or item extrusion is performed.
- Required attributes are exclusively float32 POSITION/NORMAL VEC3 and
  TEXCOORD_0 VEC2, with equal nonzero counts. Packed and interleaved attributes
  are supported. Normals must be unit length within 0.001 squared-length error.
- Non-indexed triangles or packed unsigned 8/16/32-bit indices are supported.
  Indices expand to Geometry vertices, preserving CCW triangle order. Colors
  remain under gameplay control (`hasColors = false`; vertex colors are white).
- Reject external/data-URI buffers, materials/textures, skins, animation, morphs,
  hierarchy, instancing, cameras/lights, extensions/compression, sparse and
  normalized accessors, extra attributes and incomplete triangles.
- File size is limited to 16 MiB and accessor count to 1,048,576 vertices.
  Chunk framing, buffer/view bounds, accessor bounds/stride/alignment, indices,
  and finite vertex attributes are checked before geometry is returned. Bounds
  checks use subtraction/division to avoid overflow before cgltf validation.
  No external buffer-loading function is called.

All six GLBs are browser preloads at `/models/<name>.glb`. CMake tracks them as
link dependencies and detects additions/removals. The manifest is not packaged.
Existing GSM preloads and consumers remain for Phase 4/5 reference comparisons.

## Validation and reproducible commands

Run from the repository root:

```sh
cmake -S . -B build
cmake --build build -j4
TANKGAME_TEST_GL=1 SDL_AUDIODRIVER=dummy ctest --test-dir build --output-on-failure
cmake --build build-browser -j4
```

- **258/258 native tests passed**, including eight new GLB test cases:
  [full CTest output](glb-migration-phase-3/native-tests.txt).
  Coverage includes all shipped assets, preserved attributes/index order for all
  three index widths, interleaved buffers, truncation, invalid framing,
  out-of-range references/indices, accessor size/count/alignment/stride,
  unsupported features, non-finite attributes and invalid normals. All loaded
  enemy vertices are compared with production builders, accounting for the
  documented winding reversal and normal normalization.
- The same eight loader tests passed under AddressSanitizer and
  UndefinedBehaviorSanitizer: [output](glb-migration-phase-3/sanitizers.txt).
  Standalone invocation (adjust the JSON include directory if using an installed
  dependency):

  ```sh
  c++ -std=c++14 -fsanitize=address,undefined -fno-omit-frame-pointer -g \
    -iquote src -I build/_deps/googletest-src/googletest/include \
    -I build/_deps/nlohmann_json-src/include \
    tests/test_glb_loader.cpp src/GlbLoader.cpp src/Geometry.cpp \
    build/lib/libgtest.a build/lib/libgtest_main.a -pthread \
    -o /tmp/tankgame-glb-sanitized
  (cd runtime && /tmp/tankgame-glb-sanitized --gtest_filter=GlbLoader.*)
  ```

- Native and Emscripten game builds passed. A standalone WebAssembly loader
  smoke test also loaded all six assets and checked vertex counts:
  [source](glb-migration-phase-3/wasm-smoke.cpp),
  [output](glb-migration-phase-3/wasm-smoke.txt).

  ```sh
  em++ -std=c++14 -fexceptions -iquote src src/GlbLoader.cpp \
    documentation/glb-migration-phase-3/wasm-smoke.cpp \
    --embed-file runtime/models@/models -sENVIRONMENT=node -sSINGLE_FILE=1 \
    -o /tmp/tankgame-glb-smoke.js
  node /tmp/tankgame-glb-smoke.js
  ```

- Rebuilt the Phase 1 fixture and captured its four native views using the
  [existing instructions](glb-migration-phase-1.md). All PNGs are byte-identical
  to Phase 1: [hash comparison](glb-migration-phase-3/native-comparison.json).
- Chromium 159 reached title and gameplay with no JavaScript exceptions, WebGL
  errors or context loss: [report](glb-migration-phase-3/browser.json),
  [title](glb-migration-phase-3/browser-title.png),
  [gameplay](glb-migration-phase-3/browser-gameplay.png). The gameplay capture was
  inspected. Used the existing Playwright `browser-smoke.cjs` against a local
  `python3 -m http.server 8766 --directory runtime --bind 127.0.0.1` server:

  ```sh
  NODE_PATH=/tmp/tankgame-browser-tools/node_modules node \
    documentation/glb-migration-baseline/browser-smoke.cjs \
    http://127.0.0.1:8766/tankgame-linux.html /tmp/tankgame-phase3/browser
  ```

- Generated browser preload metadata contains all six `/models/*.glb` paths.
  `git diff --check` passes.

These checks establish that the loader works and existing rendering continues
unchanged. They do not establish rendered GLB equivalence: runtime consumers
have not switched yet. Browser screenshots are startup smoke coverage, not
per-model visual comparisons. macOS/Windows were not exercised.

## Next phase

Phase 4: switch player body, player turret and item to `GlbLoader::Load`, preserve
existing transforms/colors/effects, use the already-extruded item directly, and
remove those GSM loads/preloads. Require native/browser reference comparisons
including turret rotation, pickups and overlays and a run without those GSM
files. Enemy loading and its CCW draw-state change remain Phase 5.
