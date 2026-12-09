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
