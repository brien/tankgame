# GLB migration: Phase 6 legacy pipeline removal

Status: complete for local Linux and Chromium/WebGL. Baseline: Phase 5 commit
`0daa2db458bc4617067d22a9fd4ea4a1e2bd28b5`.
See [the implementation plan](glb-migration-plan.md).

## Implementation

Removed `src/igtl_qmesh.h/.cpp`, including all OBJ/GSM writers, mesh-editing
helpers, and colored/extruded/edge variants. Removed the unused `Tank.h` include
and supplied direct math includes in Tank.cpp and PlayerManager.cpp, which had
previously received those declarations indirectly through the mesh header.
The tracked compilation database no longer lists the deleted implementation.

Removed the four unused body/turret extruded/edge catalogue entries and their
cleanup/lookup cases. Removed the item fallback quad: missing GLBs already fail
resource initialization, so that fallback could never support a running game.
Terrain, bullets, basic primitives and debug geometry remain procedural.

Moved the three migrated GSM files byte-for-byte from runtime into
`tools/model-export/legacy/`. The offline exporter now compiles a minimal
`LegacyGsmMesh` snapshot containing only the original reader and two triangle
extraction methods. Original hashes/commit and extraction details are recorded
in [snapshot provenance](../tools/model-export/legacy/README.md).
The snapshot is never compiled into the game or runtime test executable.
All six GLBs remain byte-identical; their manifest records the new source paths
and reference-code hashes. Historical regeneration and independent per-vertex
comparison remain available.

Removed six runtime tests of deleted mesh operations and one test of the deleted
fallback quad. Existing GLB loader, model catalogue, rendering and procedural
geometry tests remain. Offline tests still compare every exported vertex with
the historical source, including the item's baked extrusion.

Updated README build/model instructions and the stale Assimp reference in
AGENTS.md. The [export guide](../tools/model-export/README.md) now explains the
replacement GLB subset, provenance, validation, rebuilding and visual checks.

## Verification

- Native and Emscripten builds passed: [native log](glb-migration-phase-6/build-native.txt),
  [browser log](glb-migration-phase-6/build-browser.txt). Initial compilation
  exposed the two indirect math-header dependencies described above; final
  builds pass with direct includes.
- **252/252 native CTest tests passed**, with real OpenGL enabled and no skips:
  [output](glb-migration-phase-6/native-tests.txt). The count decreased from 259
  solely because seven tests of deleted APIs were retired.
- **7/7 offline exporter tests passed**:
  [output](glb-migration-phase-6/export-tests.txt).
- All six GLBs passed the pinned Khronos validator with **zero errors/warnings**:
  [output](glb-migration-phase-6/validation.txt). Full format reports remain
  byte-identical to the Phase 2 validator evidence.
- Source, linkage, packaging, provenance and asset-hash checks passed:
  [audit report](glb-migration-phase-6/audit.json),
  [reproducible audit](glb-migration-phase-6/audit.py). `git diff --check` passes.

The source/packaging audit checks
production sources, tracked runtime assets, native symbols, linker inputs and
browser preloads. It also checks original source hashes, unchanged reference
method bodies (apart from class name/trailing whitespace), and all six GLB hashes.
Seven pre-existing ignored local OBJ export files remain untouched; none is a
tracked runtime asset, referenced in production, or included in browser preloads.

## Visual comparisons

Before and after captures use the unchanged Phase 4 player/item fixture and
Phase 5 enemy fixture, linked against actual game objects and matching headers.
The before captures were built before the Phase 6 edits; both versions use GLB.
For historical naming compatibility the player comparator calls its before
frames `reference`, but no `--legacy-reference` switch was used in this phase.

Coverage is the same as those fixtures: player turret rotations, five pickup
colors, diagnostic overlays, all 25 enemy type combinations, body/turret yaw,
pitch/roll, damage colors and dead/player rejection. The inherited production
overlay-culling limitation documented in Phase 4 remains unchanged; visible
body/turret overlay checks use the same diagnostic fixture culling override.

**All 42 native/browser frame comparisons are byte-identical**:
[player/item: 18 frames](glb-migration-phase-6/player/comparison.json),
[enemy: 24 frames](glb-migration-phase-6/enemy/comparison.json).
Coverage assertions for rotation, visible diagnostic overlays, enemy type cells,
damage and rejection all pass. Before/after PNGs and browser reports are retained
beside those comparisons. The [player overlay](glb-migration-phase-6/player/native-after-8.png),
[enemy type row](glb-migration-phase-6/enemy/browser-after-4.png) and
[gameplay capture](glb-migration-phase-6/browser-game-gameplay.png) were inspected.

The packaged browser game reached title and gameplay with no JavaScript/WebGL
errors or context loss: [smoke report](glb-migration-phase-6/browser-game.json).
Coverage is local Linux plus Chromium 159/SwiftShader; macOS/Windows, additional
graphics hardware and exhaustive dynamic gameplay were not exercised. The prior
Phase 4 production overlay-culling and combined-process audio issues remain
outside this migration's scope. Validation uses standard isolated CTest runs.

## Reproduction

Run from the repository root:

```sh
cmake -S . -B build
cmake --build build -j4
cmake -S . -B build-browser # existing Emscripten-configured tree
cmake --build build-browser -j4
TANKGAME_TEST_GL=1 SDL_AUDIODRIVER=dummy ctest --test-dir build --output-on-failure
python3 tools/model-export/export_models.py
python3 -m unittest discover -s tools/model-export -p 'test_*.py' -v
npm ci --prefix tools/model-export --ignore-scripts
npm run --prefix tools/model-export validate
python3 documentation/glb-migration-phase-6/audit.py /tmp/tankgame-phase6/audit.json
```

For a new Emscripten build directory use the `emcmake` configuration command in
the root README. Follow the Phase 4/5 fixture build/capture/comparison commands,
using `/tmp/tankgame-phase6/player` and `/tmp/tankgame-phase6/enemy` as capture
roots. Build the before fixtures at the baseline commit and the after fixtures
from this checkout. Do not pass `--legacy-reference` to the Phase 4 helper.
For a separate baseline checkout run its Phase 4 helper there, and run each
native fixture from the matching checkout's runtime directory. Serve the capture
root over HTTP for the browser fixture scripts. Use the existing Phase 1 browser
smoke script against the rebuilt packaged game for title/gameplay checks.
