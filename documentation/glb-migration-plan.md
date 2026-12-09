# GLB model migration plan

Status: Phase 1 complete (local Linux native comparison and browser smoke checks).
Phase 2 complete: six validated GLB assets and reproducible offline exporter.
Phase 3 complete: validated GLB loader, browser packaging, native/browser builds
and rendering smoke checks.
Phase 4 complete: player/item GLB integration, native/browser reference comparisons
and no-GSM runtime checks.
Phase 5 complete: enemy GLB integration, winding/state migration, runtime builder
removal and native/browser reference comparisons.
Phase 6 complete: runtime legacy loader/helpers/assets and unused geometry
removed, offline provenance preserved, native/browser builds and visual checks
passed. All six implementation phases are complete for local Linux/Chromium.
See phase evidence for coverage limits.

## Objective and scope

Replace custom IGTL GSM assets and fixed enemy artwork with glTF 2.0 binary
(GLB) files loaded through one validated adapter into the existing Geometry
resources. Preserve appearance, gameplay colors, shaders, effects, part origins,
and gameplay behavior. Keep procedural terrain, basic primitives, and debug
geometry in code. New artwork is outside scope.

Use a pinned focused loader such as cgltf; do not reintroduce Assimp merely to
load this controlled set of assets. Support an explicit static-mesh subset,
not general scene rendering, animation, or compressed assets.

## Phase 1 — Establish the baseline

- Audit mesh resources and draw consumers.
- Record reference views of players, enemies, pickups, and player effects.
- Record dimensions, origins, transformations, normals, UVs, and triangle counts.
- Identify generated geometry to preserve, especially item extrusion.
- Remove unused cannon loading, resource construction, and browser preload.
- Remove unused body3.gsm, body4.gsm, cannon2.gsm, nowturret2.gsm, and turret.gsm
  from runtime; Git retains historical assets.

Gate: desktop and browser run and match reference scenes without the unused
assets or cannon resources. Record checks and any unverified visual coverage in
[the Phase 1 baseline](glb-migration-phase-1.md). Do not mark the gate complete
solely because compilation succeeds.

## Phase 2 — Export existing artwork

- Build an offline converter with explicit GSM layout/read/index validation.
- Export nowbody.gsm, nowturret.gsm, and body.gsm to descriptively named GLBs.
- Bake the item's existing face-normal extrusion into its geometry.
- Export fixed enemy body, turret, and barrel through their existing geometry
  builders rather than manually copying vertex arrays.
- Preserve local coordinates and part boundaries; place six assets in
  runtime/models/. Document source hashes and repeatable conversion commands.
- Keep colors under gameplay control.

Gate: GLBs pass format validation; compare rendered positions, normals, UVs,
and topology against source geometry with suitable floating-point tolerance.

Phase 2 results: [export evidence and integration conventions](glb-migration-phase-2.md).
Enemy triangles are now CCW; normals are normalized. These documented standard
format conversions preserve geometry and shading directions.

## Phase 3 — Introduce the GLB loader

- Pin a focused loader and map mesh data into Geometry.
- Define the supported static triangle subset, required attributes, node
  transform handling, and mesh selection rules.
- Validate buffers, indices, attributes, and unsupported features; include the
  asset filename in errors.
- Add assets to browser packaging and rebuild dependencies.

Gate: meaningful valid/malformed/unsupported input tests pass; desktop and
Emscripten builds succeed; existing rendering continues to work.

Phase 3 results: [loader contract and validation evidence](glb-migration-phase-3.md).

## Phase 4 — Switch player and item models

- Load player body, turret, and item from GLB.
- Preserve transforms, colors, shaders, and effects; use baked item directly.
- Remove their GSM loads and browser preloads.

Gate: desktop/browser reference comparisons cover turret rotation, pickups,
and overlays; game runs without the corresponding GSM files present.

Phase 4 results: [integration and visual comparison evidence](glb-migration-phase-4.md).

## Phase 5 — Switch enemy models

- Load enemy body, turret, and barrel through the same loader.
- Preserve existing part transforms and type-specific behavior.
- Remove fixed enemy mesh builders and migrate their tests to loaded assets.

Gate: enemy types/orientations match on desktop/browser; no runtime dependence
on hardcoded enemy artwork remains.

Phase 5 results: [enemy integration and visual comparison evidence](glb-migration-phase-5.md).

## Phase 6 — Remove the legacy pipeline

- Delete igtl_QGLMesh after all consumers are eliminated.
- Remove obsolete OBJ/GSM helpers, unused geometry variants, and migrated GSM
  runtime assets. Keep an offline converter/provenance record if useful.
- Update build instructions, including the stale Assimp reference.
- Document replacement GLB export and validation.

Gate: source/packaging audits find no runtime GSM/OBJ paths or hardcoded tank
artwork; relevant tests and desktop/browser visual checks pass.

Phase 6 results: [cleanup and validation evidence](glb-migration-phase-6.md).

## Session handoff

Update this file and the phase evidence document after each phase. Record exact
commands, results, remaining checks, and any departure from the plan. Implement
only the currently authorized phase; do not silently treat an incomplete visual
check as passed.
