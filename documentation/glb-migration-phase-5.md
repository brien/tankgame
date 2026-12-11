# GLB migration: Phase 5 enemy integration

Status: complete for local Linux and Chromium/WebGL. Baseline: Phase 4 commit
`2b42c73`. See [the implementation plan](glb-migration-plan.md).

## Implementation

`ResourceManager` loads `enemy-body.glb`, `enemy-barrel.glb` and
`enemy-turret.glb` through the same validated GLB adapter as players/items.
All six models participate in the existing load/failure/cleanup lifecycle.
The enemy pass now uses GL_CCW and restores GL_CW in `CleanupRenderState`,
including empty passes, so subsequent procedural geometry retains its prior
state. Part scales, local cannon offset, body-relative turret rotations,
type-driven colors, health multiplier and alive/player filtering are unchanged.

The three fixed enemy builders and declarations were removed from `src/Geometry`.
Their vertex lists were moved without changes into the
[offline exporter snapshot](../tools/model-export/legacy/README.md), under a
separate namespace. They are never linked into the game or its runtime tests.
This preserves reproducible historical exports and the independent geometry
comparison without keeping a runtime dependency on fixed enemy artwork.

The manifest now records the snapshot's source paths/hashes. **All six GLBs are
byte-identical to their pre-phase versions**. Original source hashes and commit
are retained in the snapshot README and historical Git manifest.

## Tests and verification

- Native and Emscripten builds succeeded. A long initial native build received
  SIGTERM without a compiler error; the incremental continuation completed.
- **259/259 native CTest tests passed**, with real OpenGL enabled:
  [full output](glb-migration-phase-5/native-tests.txt).
- Enemy geometry tests now load GLBs and check triangle counts, bounds, normals,
  UVs, CCW winding and representative local coordinates. Existing type/color,
  health, transform and filtering tests are preserved.
- Catalogue upload/cleanup/reinitialization checks now cover all six GLBs.
  A new real-GL test checks CCW enemy drawing and CW restoration after both
  populated and empty passes.
- The full C++ legacy-builder comparison was retired from the runtime loader
  test file. Equivalent per-vertex comparison remains in the offline exporter
  tests against the preserved source snapshot: **7/7 passed**, including
  deterministic output and source/manifest verification:
  [output](glb-migration-phase-5/export-tests.txt).
- Removing each enemy GLB separately from a temporary runtime caused explicit
  initialization failure naming that file; no fixed-geometry fallback exists:
  [report](glb-migration-phase-5/missing-models.json),
  [reproducible check](glb-migration-phase-5/check-missing-models.py).
- Source and native-symbol audits find no `CreateEnemyBody`, `CreateEnemyBarrel`,
  `CreateEnemyTurret` or offline snapshot linkage in production/runtime tests.
  Snapshot bodies match the baseline exactly apart from their namespace:
  [audit and asset hashes](glb-migration-phase-5/audit.json).
- `git diff --check` passes. Exported GLB bytes did not change, so the Phase 2
  format-validator results still apply without rerunning that validator.

## Visual evidence

The same [fixture source](glb-migration-phase-5/fixture.cpp) was linked against
actual pre-change native/browser game objects before production edits and again
after the migration. It exercises the production `EnemyTankRendererImpl` and
resource catalogue, with culling enabled and each version's production winding.
No alternate geometry loader or culling override is used in the visual fixture.

| Frames | Coverage |
| --- | --- |
| 0–4 | All 25 primary/secondary type combinations; each primary row contains grey, red, blue, yellow and purple bodies |
| 0–4 | Body yaw 0°, 90°, 180°, 270°, 45°; relative turret yaw 0°, 45°, 90°, 180°, 270° |
| 5–7 | Enlarged single enemy: neutral, paired 90° rotations, and independent body/aim rotation |
| 8 | Combined body and turret pitch, yaw and roll |
| 9 | Damaged health (25/100), preserving overbright colors |
| 10–11 | Dead and player data rejected without drawing |

**All 24 native/browser frame comparisons are byte-identical**:
[hashes, differences and coverage assertions](glb-migration-phase-5/comparison.json).
The comparator requires visible geometry in each live frame, each of the 25 type
cells, and nonzero image changes for orientation/health cases. Dead/player frames
must be blank. It compares each platform against its own baseline, not across
different drivers.

All before/after PNGs are retained next to the report. Examples:
[native type row](glb-migration-phase-5/native-after-4.png),
[browser combined rotation](glb-migration-phase-5/browser-after-8.png),
[browser damaged health](glb-migration-phase-5/browser-after-9.png).
The type row, combined rotation and gameplay captures were inspected.

Both browser fixtures completed without JavaScript errors:
[before](glb-migration-phase-5/browser-before.json),
[after](glb-migration-phase-5/browser-after.json).
The packaged game also reached title and gameplay with no JavaScript/WebGL
errors or context loss:
[smoke report](glb-migration-phase-5/browser-game.json),
[gameplay capture](glb-migration-phase-5/browser-game-gameplay.png).

Coverage is local Linux plus Chromium 159 using SwiftShader. Windows/macOS,
other hardware and exhaustive dynamic gameplay were not exercised. The
combined-process audio-test issue recorded in Phase 4 is outside this phase;
validation uses the repository's standard isolated CTest runner.

## Reproduction

Run from the repository root:

```sh
cmake --build build -j4
cmake --build build-browser -j4
TANKGAME_TEST_GL=1 SDL_AUDIODRIVER=dummy ctest --test-dir build --output-on-failure
python3 -m unittest discover -s tools/model-export -p 'test_*.py' -v
python3 tools/model-export/export_models.py --output /tmp/tankgame-phase5/export
python3 documentation/glb-migration-phase-5/build-fixture.py build /tmp/tankgame-phase5/native-after
python3 documentation/glb-migration-phase-5/build-fixture.py build-browser /tmp/tankgame-phase5/browser-after/index.html
(cd runtime && SDL_AUDIODRIVER=dummy /tmp/tankgame-phase5/native-after /tmp/tankgame-phase5/native-after)
python3 documentation/glb-migration-phase-5/check-missing-models.py /tmp/tankgame-phase5/native-after /tmp/tankgame-phase5/missing-models.json
```

Before captures used the same fixture/build commands on `2b42c73`, with
`native-before` and `browser-before/index.html` output names. To regenerate them
later, build that commit in a separate checkout and pass those build directories
to this phase's helper. The helper reads each build's CMake source root and uses
that checkout's headers, so differing ResourceManager layouts are not mixed.
Run the native baseline from its matching runtime directory. The before/after
fixture source itself must remain identical.

Serve `/tmp/tankgame-phase5` on localhost port 8766. With Playwright installed
outside the repository (adjust NODE_PATH if needed):

```sh
NODE_PATH=/tmp/tankgame-browser-tools/node_modules node documentation/glb-migration-phase-5/browser-fixture.cjs http://127.0.0.1:8766/browser-before/index.html /tmp/tankgame-phase5/browser-before
NODE_PATH=/tmp/tankgame-browser-tools/node_modules node documentation/glb-migration-phase-5/browser-fixture.cjs http://127.0.0.1:8766/browser-after/index.html /tmp/tankgame-phase5/browser-after
python3 documentation/glb-migration-phase-5/compare-fixtures.py /tmp/tankgame-phase5 /tmp/tankgame-phase5/comparison.json
python3 documentation/glb-migration-baseline/ppm-to-png.py /tmp/tankgame-phase5/*before-*.ppm /tmp/tankgame-phase5/*after-*.ppm
```

The PNG converter removes PPMs after encoding, so compare before conversion.
For the gameplay smoke check, serve `runtime` as `/game/` under the temporary
server root and run the existing Phase 1 `browser-smoke.cjs` against
`http://127.0.0.1:8766/game/tankgame-linux.html`.

## Next phase

Phase 6: remove the remaining runtime legacy GSM/OBJ loader and obsolete helpers,
unused geometry variants and migrated GSM assets; update build/export guidance.
The offline exporter still uses `src/igtl_qmesh` and source GSMs for its independent
player/item comparison. Decide whether to retire that oracle or move the necessary
historical source into the offline-only area before deleting runtime legacy code.
Keep the enemy snapshot/provenance record isolated from production.
