# GLB migration: Phase 4 player and item integration

Status: complete on local Linux and Chromium/WebGL. Phase 3 was complete at
commit `96a67c4`; this phase switches only player body, player turret and pickups.
See [the migration plan](glb-migration-plan.md).

## Implementation

`ResourceManager` now loads `models/player-body.glb`, `models/player-turret.glb`
and `models/item.glb` through `GlbLoader`, then uploads their validated Geometry.
The item is used directly: its 0.01 face-normal extrusion is already baked.
CPU model geometry is released during cleanup, including partial load failure.
Loader failures are logged with the offending filename and fail initialization;
there is no fallback to GSM.

Player/item transforms, winding, colors, shaders, overlay materials and charge
thresholds are unchanged. Enemy resources still use the fixed builders for
Phase 5. The three GSM preloads and their link dependencies are removed from
browser packaging. The original files remain in runtime solely for offline
provenance/reference work until Phase 6 removes legacy assets and code.

Four unused body/turret extruded/edge catalogue entries are no longer populated:
retaining their old construction would keep a runtime GSM dependency. They have
no draw consumers. Their entries and cleanup remain for Phase 6 removal; no
replacement GLB variants were invented.

## Visual comparisons

The new [fixture](glb-migration-phase-4/fixture.cpp) runs the production player
and item renderers. A test-only `GLB_MIGRATION_LEGACY_REFERENCE` build replaces
the three catalogue uploads with the exact legacy GSM builders (including item
extrusion); the normal fixture uses GLBs exclusively. No reference-loading code
is compiled into the game. Both fixture variants share identical rendering code
and platform settings. All nine native reference frames also matched captures
from the original pre-change executable before its catalogue was replaced.

Each platform compares nine 480×480 frames:

| Frames | Coverage |
| --- | --- |
| 0–3 | Turret rotations 0°, 45°, 90°, 180° with fixed body yaw and distinct body/turret colors |
| 4 | Red, blue, yellow, purple and grey pickups at different rotations |
| 5 | Opaque player reference for overlay checks |
| 6 | Charged effects with unchanged production winding/culling |
| 7 | Isolated body overlay below the charge threshold |
| 8 | Isolated body and turret overlays above the charge threshold |

**All 18 native/browser GLB-to-GSM frame comparisons are byte-identical**:
[hashes, differences and coverage assertions](glb-migration-phase-4/comparison.json).
Examples: [native turret](glb-migration-phase-4/native-after-2.png),
[browser pickups](glb-migration-phase-4/browser-after-4.png),
[browser charged overlay](glb-migration-phase-4/browser-after-8.png).
All reference and GLB images are retained beside the report. Pickup and charged
overlay captures were inspected.

As observed in Phase 1, the production effects-only comparison (5 vs 6) has no
visible change in this fixture: the inherited CW winding culls the relevant
front surfaces. Frames 7/8 disable culling **only in the diagnostic fixture** to
exercise visible textured overlays. Nonzero differences for opaque→body overlay
and body→charged turret overlay are asserted, so empty effect passes cannot
satisfy that coverage. Production culling behavior is deliberately preserved;
this migration does not fix that separate rendering behavior. Native and browser
captures are compared within each platform, not across different drivers.

## Build and test results

- Native and Emscripten builds passed.
- **259/259 standard CTest tests passed**, with real GL enabled:
  [output](glb-migration-phase-4/native-tests.txt).
- Added `VideoStartupTest.GlbModelCatalogueUploadsAndReinitializes`: verifies
  player/item GPU counts, triangle topology, normals/UVs, gameplay-controlled
  colors, cleanup and repeated initialization.
- **253/253 discovered GoogleTests passed in isolated processes from a staged
  runtime containing no GSM files**:
  [output](glb-migration-phase-4/no-gsm-ctest.txt). The additional six normal CTest
  policy/CLI checks are covered by the standard 259-test run.
- The new catalogue test also passed separately from that staged runtime:
  [output](glb-migration-phase-4/no-gsm-catalogue.txt). The native fixture rendered
  all nine GLB frames there. The native game started and rendered its title/menu
  without GSM files; the timed smoke process was stopped with timeout (exit 124):
  [log](glb-migration-phase-4/no-gsm-game.txt).
- A deliberately corrupt `models/item.glb` failed resource initialization with
  its filename in the diagnostic, even with original GSMs available:
  [output](glb-migration-phase-4/invalid-model.txt).
- Browser reference/GLB fixtures completed without JavaScript errors. Their
  filesystem reports show all three GSM files in the reference and **none** in
  the GLB build: [reference](glb-migration-phase-4/browser-reference.json),
  [GLB](glb-migration-phase-4/browser-after.json).
- The packaged browser game reached title and gameplay without JavaScript or
  WebGL errors or context loss:
  [report](glb-migration-phase-4/browser-game.json),
  [gameplay capture](glb-migration-phase-4/browser-game-gameplay.png).
- Source and generated browser preload audits find no player/item GSM paths in
  production resource loading/packaging. `git diff --check` passes.

A supplemental invocation of every GoogleTest in one process crashed in
`Mix_Volume` from `Bullet::HandleLevelCollision`, while running
`GameplayRulesTest.PurpleChargingAndYellowChildrenUseConfiguredParameters`:
[backtrace](glb-migration-phase-4/combined-process-audio.txt). That test passes
alone, its entire 11-test gameplay suite passes together, and all tests pass via
the repository's standard isolated CTest runner, both with and without GSMs.
The combined-process audio-state issue is recorded, not claimed fixed by this
model migration. macOS/Windows and additional graphics hardware were not tested.

## Reproduction

Run from the repository root with the existing native/Emscripten build trees:

```sh
cmake --build build -j4
cmake --build build-browser -j4
TANKGAME_TEST_GL=1 SDL_AUDIODRIVER=dummy ctest --test-dir build --output-on-failure
mkdir -p /tmp/tankgame-phase4
python3 documentation/glb-migration-phase-4/build-fixture.py build /tmp/tankgame-phase4/native-reference --legacy-reference
python3 documentation/glb-migration-phase-4/build-fixture.py build /tmp/tankgame-phase4/native-after
python3 documentation/glb-migration-phase-4/build-fixture.py build-browser /tmp/tankgame-phase4/browser-reference/index.html --legacy-reference
python3 documentation/glb-migration-phase-4/build-fixture.py build-browser /tmp/tankgame-phase4/browser-after/index.html
(cd runtime && SDL_AUDIODRIVER=dummy /tmp/tankgame-phase4/native-reference /tmp/tankgame-phase4/native-reference)
```

Stage the native runtime without modifying tracked assets, then run its fixture
and isolated tests (Python 3 on Linux):

```sh
python3 - <<'PY'
from pathlib import Path
root = Path.cwd()
stage = Path('/tmp/tankgame-phase4/no-gsm')
stage.mkdir(exist_ok=True)
for path in (root / 'runtime').iterdir():
    if path.suffix == '.gsm':
        continue
    dest = stage / path.name
    if not dest.exists():
        dest.symlink_to(path, target_is_directory=path.is_dir())
assert not list(stage.glob('*.gsm'))
tests = Path('/tmp/tankgame-phase4/ctest-no-gsm')
tests.mkdir(exist_ok=True)
source = next((root / 'build/tests').glob('tankgame_tests*_tests.cmake'))
(tests / 'CTestTestfile.cmake').write_text(
    source.read_text().replace(str(root / 'runtime'), str(stage)))
PY
(cd /tmp/tankgame-phase4/no-gsm && SDL_AUDIODRIVER=dummy /tmp/tankgame-phase4/native-after /tmp/tankgame-phase4/native-after)
TANKGAME_TEST_GL=1 SDL_AUDIODRIVER=dummy ctest --test-dir /tmp/tankgame-phase4/ctest-no-gsm --output-on-failure
```

Serve `/tmp/tankgame-phase4` with `python3 -m http.server 8766 --directory
/tmp/tankgame-phase4 --bind 127.0.0.1`, then use Playwright installed outside the
repository (adjust NODE_PATH to its location):

```sh
NODE_PATH=/tmp/tankgame-browser-tools/node_modules node documentation/glb-migration-phase-4/browser-fixture.cjs http://127.0.0.1:8766/browser-reference/index.html /tmp/tankgame-phase4/browser-reference
NODE_PATH=/tmp/tankgame-browser-tools/node_modules node documentation/glb-migration-phase-4/browser-fixture.cjs http://127.0.0.1:8766/browser-after/index.html /tmp/tankgame-phase4/browser-after
NODE_PATH=/tmp/tankgame-browser-tools/node_modules node documentation/glb-migration-baseline/browser-smoke.cjs http://127.0.0.1:8766/no-gsm/tankgame-linux.html /tmp/tankgame-phase4/browser-game
python3 documentation/glb-migration-phase-4/compare-fixtures.py /tmp/tankgame-phase4 /tmp/tankgame-phase4/comparison.json
python3 documentation/glb-migration-baseline/ppm-to-png.py /tmp/tankgame-phase4/*reference-*.ppm /tmp/tankgame-phase4/*after-*.ppm
```

WebGL requires RGBA readback; the fixture converts that to RGB PPM for both
platforms. The initial browser attempt using native-only RGB readback failed;
the corrected capture path produced the final evidence above.

## Next phase

Phase 5: switch enemy body, barrel and turret through the same GLB loader,
explicitly handle the exported CCW winding, preserve all part transforms and
type-specific behavior, and migrate fixed-builder tests. Remove fixed enemy
artwork only after native/browser reference checks cover its types/orientations.
