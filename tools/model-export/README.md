# Offline model export

Run from the repository root with Python 3, a C++14 compiler, Node.js, and npm:

```sh
python3 tools/model-export/export_models.py
python3 -m unittest discover -s tools/model-export -p 'test_*.py' -v
npm ci --prefix tools/model-export --ignore-scripts
npm run --prefix tools/model-export validate
```

`--output DIRECTORY` exports into a different directory; `--compiler PATH`
selects the host C++ compiler. The temporary source geometry executable is built
without OpenGL/SDL or the game build. The validator is pinned in package-lock.json
and is an offline development dependency, never linked or packaged into the game.

## Sources and guarantees

The Python reader validates the little-endian IGTL_GSMV1.0 header, counts against
available bytes, finite attributes, triangle and edge indices, and trailing data.
An absent edge block is accepted (a historical GSM variant); a partial one is not.
Edge endpoints are stored as floats in the actual legacy format. Edge colors,
flags, face colors, and material IDs are not exported because the visible mesh
paths do not consume them. Gameplay retains control of colors.

For GSM files, Python expands triangle indices and bakes the item's face-normal
extrusion, rounding multiply/add separately to float32 to match production.
The helper calls the preserved offline GSM geometry builders as an independent comparison.
It is invoked only after validation; do not use the legacy helper directly with
untrusted GSM files. Enemy assets come from the offline-only `LegacyEnemyGeometry` snapshot moved
from the production builders in Phase 5. See [snapshot provenance](legacy/README.md).
The snapshot is never linked into the game or its runtime tests.

The manifest records source and output SHA-256 hashes, triangle counts, winding
changes, and extrusion. Export is deterministic, without timestamps or absolute
paths in the assets. The test decoder independently reads GLB accessors and
compares all positions, UVs, normalized normal directions, and triangle ordering
against the compiled GSM builders and offline enemy snapshot. It restores enemy triangle ordering
only for that comparison. These tests are separate from the runtime CTest suite.

## Export contract and later integration

Each GLB has one identity node, one non-indexed TRIANGLES primitive, and float32
POSITION, NORMAL, and TEXCOORD_0 attributes. No node transforms, external buffers,
materials, textures, animation, compression, or custom extensions are required.
Local origins, units, positions, and UVs are unchanged. Keep current part
transforms when loading these assets; do not automatically center or unitize.

- player-body.glb: legacy/nowbody.gsm, 304 triangles.
- player-turret.glb: legacy/nowturret.gsm, 148 triangles.
- item.glb: legacy/body.gsm, 80 triangles; extrusion 0.01 already baked.
- enemy-body.glb: CreateEnemyBody, 12 triangles.
- enemy-barrel.glb: CreateEnemyBarrel, 12 triangles.
- enemy-turret.glb: CreateEnemyTurret, 8 triangles.

All normals are normalized for glTF. The player body contains 16 source vertices
with materially non-unit normals; the others differ from unit length only by
rounding. The current vertex shader normalizes transformed normals before
lighting, so positive length normalization preserves the shading direction.
Raw normal magnitudes are intentionally not preserved in a custom attribute.

Enemy triangles are reversed to glTF's counterclockwise front-face convention.
The Phase 5 enemy renderer uses GL_CCW for these meshes and restores GL_CW
when its pass ends. Do not load these assets with the old winding state.
Player/item triangle order is unchanged.

UVs are retained even though the files have no materials: player overlays use
them. The Khronos validator reports UNUSED_OBJECT information for unused UVs;
there are no errors or warnings. The runtime loader preserves these UVs.

Phase 3 adds the validated `GlbLoader` adapter and browser preloads; see the
[loader contract](../../documentation/glb-migration-phase-3.md). Phase 4 switches
player body, turret and item consumers to GLB; see the
[integration evidence](../../documentation/glb-migration-phase-4.md). Phase 5 also
switches enemy consumers to GLB with CCW winding; see the
[enemy integration evidence](../../documentation/glb-migration-phase-5.md).
The three enemy builders now live exclusively in `legacy/` for regeneration;
their manifest source paths/hashes changed, while all GLB bytes are unchanged.
Phase 6 moves the three GSM inputs and the minimal reference reader/builders
into `legacy/`. The game and runtime tests have no legacy loader dependency.
All six GLB files remain byte-identical; only manifest provenance paths changed.

## Replacing a model

Export each part separately to binary glTF 2.0 using the contract above and the
[validated loader subset](../../documentation/glb-migration-phase-3.md).
Bake transforms into positions; omit even explicit identity node transforms.
Keep the existing origin, scale, UVs and part boundaries. Emit exactly POSITION,
NORMAL and TEXCOORD_0 as float32, with finite values and nonzero unit normals.
Use a single triangle primitive with no material, colors, hierarchy, animation,
compression, or extensions. The runtime also accepts packed unsigned indices.
Preserve the winding expected by each production renderer; verify culling in
both native and browser views. Colors and textures remain gameplay-controlled.

Put replacements under the existing six names in `runtime/models/`. Record
source provenance and output hashes in `manifest.json`; rebuild the browser so
its preloaded assets are refreshed. Run the pinned validator above, then:

```sh
cmake --build build --parallel 4
TANKGAME_TEST_GL=1 SDL_AUDIODRIVER=dummy ctest --test-dir build --output-on-failure
cmake --build build-browser --parallel 4
```

Compare native/browser player rotations, pickups, overlays and enemy types
using the Phase 4/5 fixtures. A format-valid GLB can still violate the narrower
runtime contract or change appearance. The offline comparison tests deliberately
require equivalence with the historical artwork; intentional art replacements
need reviewed reference/test/provenance updates. Running `export_models.py`
regenerates the historical assets and would overwrite replacements.
