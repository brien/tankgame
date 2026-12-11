#pragma once

#include "../../../src/Geometry.h"

// Offline provenance/export only. Never link into the game or its runtime tests.
namespace LegacyEnemyGeometry
{
Geometry CreateEnemyBody();
Geometry CreateEnemyBarrel();
Geometry CreateEnemyTurret();
}
