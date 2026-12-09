# GLB migration: Phase 2 export results

Status: complete. Work based on Phase 1 commit `94e7c7d` on
`feature/glb-model-migration`. No runtime loading or browser preload changes.

## Artifacts

Six GLB 2.0 files are in [runtime/models](../runtime/models), with source and
output hashes in [manifest.json](../runtime/models/manifest.json).
Repeatable commands and integration conventions are documented in the
[offline exporter README](../tools/model-export/README.md).

The exporter validates the GSM structure, expands the same triangle lists used
by the renderer, and bakes the item extrusion. Enemy geometry is obtained by
compiling and calling the existing SimpleGeometry builders. No enemy artwork
was manually reconstructed or redesigned.

## Necessary convention changes

Enemy triangles now use glTF's counterclockwise front-face convention. Their
local coordinates and normals are unchanged in direction. Phase 5 must update
the enemy draw state's winding, or intentionally reverse triangles on import.

Normals are normalized, including 16 non-unit player-body source vertices.
The vertex shader already normalizes each transformed normal before calculating
lighting (`GraphicsCapabilities.cpp`), so the change preserves its direction.
Comparisons therefore check normalized directions, not original magnitudes.
This avoids exporting invalid glTF normals or introducing custom attributes.
All positions, local origins, part boundaries, and UVs are preserved.

## Validation

- Seven offline tests passed: malformed/truncated/excessive-count GSM blocks,
  non-finite attributes, invalid triangle/edge indices, trailing bytes, a known
  extrusion fixture, deterministic output, and full geometry comparisons.
  [Test output](glb-migration-phase-2/tests.txt).
- The independent decoder compares the exported GLBs with compiled production
  geometry (not a second copy of the enemy arrays). All position and UV errors
  are **zero**. Maximum normalized-normal component error is below **3e-8**;
  all 564 triangles retain correspondence after accounting for enemy winding.
  [Comparison report](glb-migration-phase-2/geometry-comparison.json).
- All six assets pass Khronos glTF Validator **2.0.0-dev.3.10**, with **zero
  errors and zero warnings**. UVs without a material produce informational
  UNUSED_OBJECT messages; retaining them is intentional for existing overlays.
  [Full validator report](glb-migration-phase-2/validator.json).
- A second complete export to a temporary directory was byte-compared with all
  six checked-in candidates and their manifest; output is reproducible.
- `git diff --check` passes. No production source/build files changed, so the
  runtime CTest suite and browser visual tests were not repeated for this phase.

The files have not yet been rendered by the game. Visual equivalence after
loader integration remains a Phase 4/5 gate; geometry equivalence and format
validation satisfy Phase 2 without claiming unperformed visual testing.

## Next phase

Phase 3: implement the focused GLB loader and supported static-mesh validation,
then add assets to browser packaging. Keep gameplay shaders/colors and existing
part transforms. Do not extrude item.glb a second time. Handle enemy winding
explicitly when those consumers switch in Phase 5.
