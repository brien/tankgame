# Offline enemy artwork snapshot

The three builders in EnemyGeometry.cpp were moved verbatim from
`src/Geometry.cpp` at commit `2b42c73`, changing only the namespace to
`LegacyEnemyGeometry`. Their vertex helper is unchanged. The declarations use
the existing Geometry value type; no rendering, SDL or OpenGL is needed.

Original source SHA-256:

- Geometry.cpp: `0502b3274582a288f46a9cc09377f0a868c4ec5608e590bf3cb6f6bb40d1af9b`
- Geometry.h: `49ff73bc3d76f0a1b4b00c467e5610528f6df3c6850641e4bb00f1fde0fd898a`

Phase 5 removes these builders from production. This offline snapshot keeps
historical regeneration and independent geometry comparisons available without
linking fixed enemy artwork into the game or runtime test executable. The model
manifest now records this snapshot's paths/hashes; all six GLB bytes are unchanged.

## GSM reference snapshot (Phase 6)

`nowbody.gsm`, `nowturret.gsm`, and `body.gsm` moved byte-for-byte from
`runtime/` at commit `0daa2db458bc4617067d22a9fd4ea4a1e2bd28b5`.
[gsm-source-hashes.json](gsm-source-hashes.json) records their original paths
and SHA-256 hashes, together with the original `src/igtl_qmesh` source hashes.

`GsmGeometry.cpp` preserves only `LoadGSM`, `CreateTriangleGeometry`, and
`CreateTriangleExtrudedGeometry` from that source, changing the class name to
`LegacyGsmMesh` and removing trailing whitespace. The header retains their data types and storage; vectors use
their default lifecycle. OBJ/GSM writers, mesh editing, colored/edge variants,
and the rest of the obsolete API are deleted. This reference is compiled only
by the offline exporter, after its strict Python validation of all input bytes.
It is not a supported general-purpose loader. The production loader is GLB-only.

Historical Phase 4 `--legacy-reference` fixtures require a checkout of Phase 4
or Phase 5, where the original runtime loader and GSM paths still exist. The
normal GLB fixtures continue to work in the current checkout.
