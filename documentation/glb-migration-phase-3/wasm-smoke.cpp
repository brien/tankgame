#include "GlbLoader.h"
#include <iostream>
int main() {
    const char* names[] = {"player-body", "player-turret", "item", "enemy-body", "enemy-barrel", "enemy-turret"};
    const unsigned counts[] = {912,444,240,36,36,24};
    for (unsigned i=0; i<6; ++i) {
        auto geometry = GlbLoader::Load(std::string("models/")+names[i]+".glb");
        if (geometry.vertices.size()!=counts[i]) return 1;
        std::cout << names[i] << ": " << geometry.vertices.size() << " vertices\n";
    }
}
