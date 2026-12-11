// Offline oracle: GSM geometry plus preserved pre-migration enemy builders.
#include "Geometry.h"
#include "legacy/EnemyGeometry.h"
#include "legacy/GsmGeometry.h"
#include <cstdio>
#include <iomanip>
#include <iostream>
#include <stdexcept>

void Write(const Geometry& mesh) {
    if (mesh.topology != PrimitiveTopology::TRIANGLES || !mesh.hasNormals || !mesh.hasTextureCoordinates)
        throw std::runtime_error("Expected triangles with normals and UVs");
    std::cout << '[';
    bool first = true;
    for (const auto& v : mesh.vertices) {
        if (!first) std::cout << ',';
        first = false;
        std::cout << '[' << v.x << ',' << v.y << ',' << v.z << ','
                  << v.normalX << ',' << v.normalY << ',' << v.normalZ << ',' << v.u << ',' << v.v << ']';
    }
    std::cout << ']';
}
int main(int argc, char** argv) {
    if (argc != 2) return 1;
    std::cout << std::setprecision(9) << '{';
    const char* names[] = {"player-body", "player-turret", "item"};
    const char* files[] = {"nowbody.gsm", "nowturret.gsm", "body.gsm"};
    for (int i=0; i<3; ++i) {
        // Caller validates the GSM files before invoking this legacy reader.
        FILE* file = std::fopen((std::string(argv[1])+"/"+files[i]).c_str(), "rb");
        if (!file) return 2;
        LegacyGsmMesh mesh;
        const bool ok = mesh.LoadGSM(file); std::fclose(file);
        if (!ok) return 3;
        if (i) std::cout << ',';
        std::cout << '"' << names[i] << "\":";
        Write(i==2 ? mesh.CreateTriangleExtrudedGeometry(.01f) : mesh.CreateTriangleGeometry());
    }
    std::cout << ",\"enemy-body\":"; Write(LegacyEnemyGeometry::CreateEnemyBody());
    std::cout << ",\"enemy-barrel\":"; Write(LegacyEnemyGeometry::CreateEnemyBarrel());
    std::cout << ",\"enemy-turret\":"; Write(LegacyEnemyGeometry::CreateEnemyTurret());
    std::cout << "}\n";
}
