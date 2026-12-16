#pragma once
#include "SpecialController.h"
class Player;
class GameWorld;
namespace Special {
class SpecialActivation {
public:
    static WeaponContext Context(const Player& player);
    static ActivationState Request(Player& player, GameWorld& world, float input, float dt);
};
}
