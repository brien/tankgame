#pragma once
#include "../Bullet.h"
#include <vector>
class Tank;
namespace Special {
class SpecialAttackExecutor {
public:
    static bool Supports(const Tank& tank);
    static std::vector<Bullet> Prepare(const Tank& tank, float input, float dt,
        std::shared_ptr<const Gameplay::GameplayDefinitions> definitions);
};
}
