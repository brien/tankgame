// Offline-only snapshot of the enemy builders removed in GLB migration Phase 5.
#include "EnemyGeometry.h"

namespace
{
GeometryVertex VertexWithNormal(float x, float y, float z, float u, float v,
                                float normalX, float normalY, float normalZ)
{
    return {x, y, z, u, v, normalX, normalY, normalZ};
}
}

// Legacy enemy body: preserve triangle order, normals and UVs.
Geometry LegacyEnemyGeometry::CreateEnemyBody()
{
    Geometry geometry;
    geometry.topology = PrimitiveTopology::TRIANGLES;
    geometry.hasTextureCoordinates = true;
    geometry.hasNormals = true;
    geometry.vertices = {
        VertexWithNormal(4, 0, -4, 0.000000f, 0.000000f, 0.894427f, -0.447214f, 0.000000f),
        VertexWithNormal(4, 0, 4, 1.000000f, 0.000000f, 0.894427f, -0.447214f, 0.000000f),
        VertexWithNormal(5, 2, 3, 1.000000f, 1.000000f, 0.894427f, -0.447214f, 0.000000f),
        VertexWithNormal(4, 0, -4, 0.000000f, 0.000000f, 0.894427f, -0.447214f, 0.000000f),
        VertexWithNormal(5, 2, 3, 1.000000f, 1.000000f, 0.894427f, -0.447214f, 0.000000f),
        VertexWithNormal(5, 2, -3, 0.000000f, 1.000000f, 0.894427f, -0.447214f, 0.000000f),
        VertexWithNormal(-4, 0, -4, 0.000000f, 0.000000f, -0.894427f, -0.447214f, 0.000000f),
        VertexWithNormal(-5, 2, -5, 0.000000f, 1.000000f, -0.894427f, -0.447214f, 0.000000f),
        VertexWithNormal(-5, 2, 5, 1.000000f, 1.000000f, -0.894427f, -0.447214f, 0.000000f),
        VertexWithNormal(-4, 0, -4, 0.000000f, 0.000000f, -0.894427f, -0.447214f, 0.000000f),
        VertexWithNormal(-5, 2, 5, 1.000000f, 1.000000f, -0.894427f, -0.447214f, 0.000000f),
        VertexWithNormal(-4, 0, 4, 1.000000f, 0.000000f, -0.894427f, -0.447214f, 0.000000f),
        VertexWithNormal(4, 0, -4, 0.000000f, 0.000000f, 0.182574f, 0.365148f, -0.912871f),
        VertexWithNormal(5, 2, -3, 0.000000f, 1.000000f, 0.182574f, 0.365148f, -0.912871f),
        VertexWithNormal(-5, 2, -5, 0.000000f, 1.000000f, 0.182574f, 0.365148f, -0.912871f),
        VertexWithNormal(4, 0, -4, 0.000000f, 0.000000f, 0.000000f, -0.447214f, -0.894427f),
        VertexWithNormal(-5, 2, -5, 0.000000f, 1.000000f, 0.000000f, -0.447214f, -0.894427f),
        VertexWithNormal(-4, 0, -4, 0.000000f, 0.000000f, 0.000000f, -0.447214f, -0.894427f),
        VertexWithNormal(4, 0, 4, 1.000000f, 0.000000f, 0.000000f, -0.447214f, 0.894427f),
        VertexWithNormal(-4, 0, 4, 1.000000f, 0.000000f, 0.000000f, -0.447214f, 0.894427f),
        VertexWithNormal(-5, 2, 5, 1.000000f, 1.000000f, 0.000000f, -0.447214f, 0.894427f),
        VertexWithNormal(4, 0, 4, 1.000000f, 0.000000f, 0.182574f, 0.365148f, 0.912871f),
        VertexWithNormal(-5, 2, 5, 1.000000f, 1.000000f, 0.182574f, 0.365148f, 0.912871f),
        VertexWithNormal(5, 2, 3, 1.000000f, 1.000000f, 0.182574f, 0.365148f, 0.912871f),
        VertexWithNormal(5, 2, -3, 0.000000f, 1.000000f, 0.000000f, 1.000000f, 0.000000f),
        VertexWithNormal(5, 2, 3, 1.000000f, 1.000000f, 0.000000f, 1.000000f, 0.000000f),
        VertexWithNormal(-5, 2, 5, 1.000000f, 1.000000f, 0.000000f, 1.000000f, 0.000000f),
        VertexWithNormal(5, 2, -3, 0.000000f, 1.000000f, 0.000000f, 1.000000f, 0.000000f),
        VertexWithNormal(-5, 2, 5, 1.000000f, 1.000000f, 0.000000f, 1.000000f, 0.000000f),
        VertexWithNormal(-5, 2, -5, 0.000000f, 1.000000f, 0.000000f, 1.000000f, 0.000000f),
        VertexWithNormal(4, 0, -4, 0.000000f, 0.000000f, 0.000000f, -1.000000f, 0.000000f),
        VertexWithNormal(-4, 0, -4, 0.000000f, 0.000000f, 0.000000f, -1.000000f, 0.000000f),
        VertexWithNormal(-4, 0, 4, 1.000000f, 0.000000f, 0.000000f, -1.000000f, 0.000000f),
        VertexWithNormal(4, 0, -4, 0.000000f, 0.000000f, 0.000000f, -1.000000f, 0.000000f),
        VertexWithNormal(-4, 0, 4, 1.000000f, 0.000000f, 0.000000f, -1.000000f, 0.000000f),
        VertexWithNormal(4, 0, 4, 1.000000f, 0.000000f, 0.000000f, -1.000000f, 0.000000f),
    };
    return geometry;
}

// Legacy enemy barrel: preserve triangle order, normals and UVs.
Geometry LegacyEnemyGeometry::CreateEnemyBarrel()
{
    Geometry geometry;
    geometry.topology = PrimitiveTopology::TRIANGLES;
    geometry.hasTextureCoordinates = true;
    geometry.hasNormals = true;
    geometry.vertices = {
        VertexWithNormal(3, 2, 2, 0.000000f, 0.000000f, 0.163846f, -0.081923f, 0.983078f),
        VertexWithNormal(-3, 2, 3, 1.000000f, 0.000000f, 0.163846f, -0.081923f, 0.983078f),
        VertexWithNormal(-2, 4, 3, 1.000000f, 1.000000f, 0.163846f, -0.081923f, 0.983078f),
        VertexWithNormal(3, 2, 2, 0.000000f, 0.000000f, 0.180156f, -0.041001f, 0.982783f),
        VertexWithNormal(-2, 4, 3, 1.000000f, 1.000000f, 0.180156f, -0.041001f, 0.982783f),
        VertexWithNormal(3, 4, 2, 0.000000f, 1.000000f, 0.180156f, -0.041001f, 0.982783f),
        VertexWithNormal(3, 2, -2, 0.000000f, 0.000000f, 0.196116f, 0.000000f, -0.980581f),
        VertexWithNormal(3, 4, -2, 0.000000f, 1.000000f, 0.196116f, 0.000000f, -0.980581f),
        VertexWithNormal(-2, 4, -3, 1.000000f, 1.000000f, 0.196116f, 0.000000f, -0.980581f),
        VertexWithNormal(3, 2, -2, 0.000000f, 0.000000f, 0.180156f, -0.041001f, -0.982783f),
        VertexWithNormal(-2, 4, -3, 1.000000f, 1.000000f, 0.180156f, -0.041001f, -0.982783f),
        VertexWithNormal(-3, 2, -3, 1.000000f, 0.000000f, 0.180156f, -0.041001f, -0.982783f),
        VertexWithNormal(3, 2, 2, 0.000000f, 0.000000f, 1.000000f, 0.000000f, 0.000000f),
        VertexWithNormal(3, 4, 2, 0.000000f, 1.000000f, 1.000000f, 0.000000f, 0.000000f),
        VertexWithNormal(3, 4, -2, 0.000000f, 1.000000f, 1.000000f, 0.000000f, 0.000000f),
        VertexWithNormal(3, 2, 2, 0.000000f, 0.000000f, 1.000000f, 0.000000f, 0.000000f),
        VertexWithNormal(3, 4, -2, 0.000000f, 1.000000f, 1.000000f, 0.000000f, 0.000000f),
        VertexWithNormal(3, 2, -2, 0.000000f, 0.000000f, 1.000000f, 0.000000f, 0.000000f),
        VertexWithNormal(-3, 2, 3, 1.000000f, 0.000000f, -0.894427f, 0.447214f, 0.000000f),
        VertexWithNormal(-3, 2, -3, 1.000000f, 0.000000f, -0.894427f, 0.447214f, 0.000000f),
        VertexWithNormal(-2, 4, -3, 1.000000f, 1.000000f, -0.894427f, 0.447214f, 0.000000f),
        VertexWithNormal(-3, 2, 3, 1.000000f, 0.000000f, -0.894427f, 0.447214f, 0.000000f),
        VertexWithNormal(-2, 4, -3, 1.000000f, 1.000000f, -0.894427f, 0.447214f, 0.000000f),
        VertexWithNormal(-2, 4, 3, 1.000000f, 1.000000f, -0.894427f, 0.447214f, 0.000000f),
        VertexWithNormal(3, 4, 2, 0.000000f, 1.000000f, 0.000000f, 1.000000f, 0.000000f),
        VertexWithNormal(-2, 4, 3, 1.000000f, 1.000000f, 0.000000f, 1.000000f, 0.000000f),
        VertexWithNormal(-2, 4, -3, 1.000000f, 1.000000f, 0.000000f, 1.000000f, 0.000000f),
        VertexWithNormal(3, 4, 2, 0.000000f, 1.000000f, 0.000000f, 1.000000f, 0.000000f),
        VertexWithNormal(-2, 4, -3, 1.000000f, 1.000000f, 0.000000f, 1.000000f, 0.000000f),
        VertexWithNormal(3, 4, -2, 0.000000f, 1.000000f, 0.000000f, 1.000000f, 0.000000f),
        VertexWithNormal(3, 2, 2, 0.000000f, 0.000000f, 0.000000f, -1.000000f, 0.000000f),
        VertexWithNormal(3, 2, -2, 0.000000f, 0.000000f, 0.000000f, -1.000000f, 0.000000f),
        VertexWithNormal(-3, 2, -3, 1.000000f, 0.000000f, 0.000000f, -1.000000f, 0.000000f),
        VertexWithNormal(3, 2, 2, 0.000000f, 0.000000f, 0.000000f, -1.000000f, 0.000000f),
        VertexWithNormal(-3, 2, -3, 1.000000f, 0.000000f, 0.000000f, -1.000000f, 0.000000f),
        VertexWithNormal(-3, 2, 3, 1.000000f, 0.000000f, 0.000000f, -1.000000f, 0.000000f),
    };
    return geometry;
}

// Legacy enemy turret: preserve triangle order, normals and UVs.
Geometry LegacyEnemyGeometry::CreateEnemyTurret()
{
    Geometry geometry;
    geometry.topology = PrimitiveTopology::TRIANGLES;
    geometry.hasTextureCoordinates = true;
    geometry.hasNormals = true;
    geometry.vertices = {
        VertexWithNormal(-3, 4, -0.25f, 0.000000f, -0.707107f, 0.000000f, 1.000000f, 0.000000f),
        VertexWithNormal(5, 4, -0.25f, 0.000000f, 0.000000f, 0.000000f, 1.000000f, 0.000000f),
        VertexWithNormal(5, 4, 0.25f, 1.000000f, 0.000000f, 0.000000f, 1.000000f, 0.000000f),
        VertexWithNormal(-3, 4, -0.25f, 1.000000f, 1.000000f, 0.000000f, 1.000000f, 0.000000f),
        VertexWithNormal(5, 4, 0.25f, 0.000000f, 0.000000f, 0.000000f, 1.000000f, 0.000000f),
        VertexWithNormal(-3, 4, 0.25f, 1.000000f, 1.000000f, 0.000000f, 1.000000f, 0.000000f),
        VertexWithNormal(-3, 4, -0.25f, 0.000000f, 1.000000f, 0.000000f, -0.707107f, -0.707107f),
        VertexWithNormal(-3, 3, 0, 0.000000f, 0.000000f, 0.000000f, -0.707107f, -0.707107f),
        VertexWithNormal(5, 3, 0, 0.000000f, 1.000000f, 0.000000f, -0.707107f, -0.707107f),
        VertexWithNormal(-3, 4, -0.25f, 1.000000f, 1.000000f, 0.000000f, -0.707107f, -0.707107f),
        VertexWithNormal(5, 3, 0, 0.000000f, 0.000000f, 0.000000f, -0.707107f, -0.707107f),
        VertexWithNormal(5, 4, -0.25f, 1.000000f, 1.000000f, 0.000000f, -0.707107f, -0.707107f),
        VertexWithNormal(-3, 4, -0.25f, 1.000000f, 0.000000f, -1.000000f, 0.000000f, 0.000000f),
        VertexWithNormal(-3, 4, 0.25f, 0.000000f, 0.000000f, -1.000000f, 0.000000f, 0.000000f),
        VertexWithNormal(-3, 3, 0, 0.000000f, 1.000000f, -1.000000f, 0.000000f, 0.000000f),
        VertexWithNormal(5, 4, -0.25f, 0.000000f, 1.000000f, 1.000000f, 0.000000f, 0.000000f),
        VertexWithNormal(5, 3, 0, 1.000000f, 0.000000f, 1.000000f, 0.000000f, 0.000000f),
        VertexWithNormal(5, 4, 0.25f, 1.000000f, 0.000000f, 1.000000f, 0.000000f, 0.000000f),
        VertexWithNormal(-3, 4, 0.25f, 1.000000f, 1.000000f, 0.000000f, -0.707107f, 0.707107f),
        VertexWithNormal(5, 4, 0.25f, 0.000000f, 1.000000f, 0.000000f, -0.707107f, 0.707107f),
        VertexWithNormal(5, 3, 0, 1.000000f, 1.000000f, 0.000000f, -0.707107f, 0.707107f),
        VertexWithNormal(-3, 4, 0.25f, 1.000000f, 1.000000f, 0.000000f, -0.707107f, 0.707107f),
        VertexWithNormal(5, 3, 0, 0.000000f, 1.000000f, 0.000000f, -0.707107f, 0.707107f),
        VertexWithNormal(-3, 3, 0, 1.000000f, 1.000000f, 0.000000f, -0.707107f, 0.707107f),
    };
    return geometry;
}
