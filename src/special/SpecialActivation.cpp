#include "SpecialActivation.h"
#include "SpecialAttackExecutor.h"
#include "../Player.h"
#include "../GameWorld.h"
#include <algorithm>
#include <cmath>
namespace Special {
WeaponContext SpecialActivation::Context(const Player& player) {
    const auto* tank = player.GetControlledTank();
    WeaponContext context;
    context.livingControlledTank = tank && tank->alive && tank->health > 0;
    if (tank) {
        context.supported = SpecialAttackExecutor::Supports(*tank);
        context.recoverySeconds = tank->GetStats().weapon.fireIntervalSeconds - tank->fireTimer;
        // Preserve the shared firing gate's strict greater-than boundary.
        if (context.recoverySeconds == 0) context.recoverySeconds = 1e-9;
    }
    return context;
}
ActivationState SpecialActivation::Request(Player& player, GameWorld& world, float input, float dt) {
    auto& controller = player.GetSpecialController();
    const auto state = controller.GetStatus(Context(player)).state;
    if (state != ActivationState::Ready) { controller.Reject(); return state; }
    auto& tank = *player.GetControlledTank();
    auto attack = SpecialAttackExecutor::Prepare(tank, input, dt, world.GetGameplayDefinitions());
    if (attack.empty()) { controller.Reject(); return ActivationState::UnsupportedAttack; }
    for (const auto& bullet : attack) world.CreateBullet(bullet);
    controller.Spend();
    tank.fireTimer = 0;
    return ActivationState::Ready;
}
}
