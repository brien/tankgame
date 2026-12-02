# GLB migration: Phase 1 baseline and cleanup

Status: Phase 1 complete for local Linux desktop and Chromium smoke coverage. Source baseline: e3e31f44d2a28144634cfe0458e75f764735d4e5.
See [the full implementation plan](glb-migration-plan.md).

## Resource audit

| Resource | Source | Current consumers |
| --- | --- | --- |
| TankBody | nowbody.gsm | Player opaque body and star overlay |
| TankTurret | nowturret.gsm | Player opaque turret and charged star overlay |
| Item | body.gsm, face-normal extrusion 0.01 | All pickup types |
| EnemyBody / EnemyBarrel / EnemyTurret | SimpleGeometry builders | EnemyTankRendererImpl |
| TankCannon, extruded cannon, cannon edges | cannon.gsm | None; removed in Phase 1 |
| Player body/turret extruded and edge variants | GSM-derived | None; retain until legacy cleanup |

No configuration-driven model selection exists. Enemy types share the fixed
geometry; gameplay determines colors and transforms. Body/turret overlays reuse
the standard geometry, not the extruded variants.

Removed runtime files: body3.gsm, body4.gsm, cannon2.gsm, nowturret2.gsm,
turret.gsm, and cannon.gsm (139,434 bytes total). The first five were already
excluded from browser packaging. Cannon removal also removes its three resource
entries, mesh load, generated geometry, cleanup, and browser dependency/preload.
Historical assets remain recoverable from the baseline Git revision.

## Geometry contracts for conversion

Exact source hashes, counts, referenced position bounds, normal ranges, UV ranges,
and item extruded bounds are in [mesh-inventory.json](glb-migration-baseline/mesh-inventory.json).
Bounds there are local coordinates; preserve the origin, not just dimensions.
Player body: 600 source vertices / 304 triangles. Turret: 272 / 148.
Item: 42 / 80. Runtime expands triangle indices into vertices.

- Player body model: translation to position plus Y=0.05, then X rotation,
  Y rotation `-bodyY-90`, and Z rotation. Turret inherits that model, adds Y=0.10,
  then X rotation, Y rotation `-turretY+180`, and Z rotation.
- Player opaque body/turret use counterclockwise front faces. The renderer then
  restores clockwise winding. Preserve existing behavior during migration.
- Item positions are offset by `0.01 * faceNormal` independently per face; this
  does not add side faces. Preserve original vertex normals and UVs. Item model
  is translation, rotation Y=`-rotationY`, then rotation Z=90 degrees.
- Enemy meshes use clockwise winding and have normals and UVs. Body/barrel/turret
  have 12/12/8 triangles respectively. Local bounds (X, Y, Z): body [-5,5], [0,2],
  [-5,5]; barrel [-3,3], [2,4], [-3,3]; turret [-3,5], [3,4], [-0.25,0.25].
- Enemy body uses scale 0.06 after body pose. Upper assembly uses scale 0.6 then
  turret rotations; barrel adds scale 0.1, turret adds X translation 0.1 then
  scale 0.1. Preserve the existing names even though their shapes may suggest
  alternative body-part names. `tests/test_enemy_renderer.cpp` protects poses,
  bounds, winding, and normals.
- Preserve gameplay color multiplication and shader behavior; imported materials
  should not override them in this migration.

## Reproducible visual evidence

[fixture.cpp](glb-migration-baseline/fixture.cpp) exercises production renderers
at fixed poses with the current resource catalogue. Frames 0–3 are player,
enemy, pickup, and charged player overlay. Before captures were taken before
removing the cannon resources. These are local Linux reference views, not
cross-driver pixel goldens or comprehensive gameplay qualification.

From the repository root, build then run from runtime:

```sh
cmake --build build --parallel 4
python3 documentation/glb-migration-baseline/build-fixture.py
(cd runtime && SDL_AUDIODRIVER=dummy /tmp/tankgame-model-fixture ../documentation/glb-migration-baseline/after)
python3 documentation/glb-migration-baseline/ppm-to-png.py documentation/glb-migration-baseline/after-*.ppm
TANKGAME_TEST_GL=1 SDL_AUDIODRIVER=dummy ctest --test-dir build --output-on-failure
cmake --build build-browser --parallel 4
```

The fixture build helper uses the native CMake link command; it is a Linux audit
utility rather than a new production build target. Browser smoke captures use
`browser-smoke.cjs` with Playwright, a localhost HTTP server, and an output prefix.
They cover title and gameplay startup plus WebGL error/context-loss checks;
random gameplay screenshots are not asserted pixel-identical.

## Validation results and handoff

- Native and Emscripten builds passed after removing all six files.
- Final CTest run: **250/250 passed**, with `TANKGAME_TEST_GL=1` and dummy audio.
  [Full output](glb-migration-baseline/native-tests.txt). An earlier run started
  before relinking the tests and failed three resource/startup checks because the
  old binary still required cannon.gsm; the final run used the rebuilt binary.
- All four native before/after PNGs are byte-identical:
  [comparison hashes](glb-migration-baseline/native-comparison.json).
- Preserved pre-cleanup and rebuilt browser releases both reached title and game
  setup with no JavaScript exceptions, WebGL errors, or context loss:
  [before](glb-migration-baseline/browser-before.json),
  [after](glb-migration-baseline/browser-after.json).
- Reviewed the native model captures and cleaned browser gameplay capture.
  Browser screenshots are startup smoke evidence, not deterministic per-model
  pixel comparisons. Windows/macOS and additional hardware were not exercised.
- Frame 3 invokes charged player overlay passes but is visually identical to
  frame 0 in this isolated fixture. It records existing behavior; it does not
  establish independently visible overlay coverage. Preserve gameplay reference
  screenshots and existing effect tests for follow-up migration validation.
- Source audit finds no remaining cannon asset/resource references in src,
  tests, or CI. `git diff --check` passes.

Next authorized work would be Phase 2: export the six visible meshes. No GLB
loader or conversion implementation has been introduced in Phase 1.
