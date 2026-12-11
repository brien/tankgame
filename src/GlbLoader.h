#pragma once

#include "Geometry.h"
#include <cstddef>
#include <string>

namespace GlbLoader
{
// Static, single-mesh GLB subset; throws std::runtime_error with the asset name.
// Local coordinates, UVs and CCW triangle order are preserved. No GL context needed.
Geometry Load(const std::string& filename);
Geometry LoadMemory(const void* bytes, std::size_t size, const std::string& assetName);
}
