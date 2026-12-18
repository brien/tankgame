#include "SpecialAttackExecutor.h"
#include "../Tank.h"
#include "../math.h"
#include <cmath>
namespace Special {
bool SpecialAttackExecutor::Supports(const Tank& tank) {
    const auto type = tank.GetPrimaryType();
    const auto& patterns = tank.GetGameplayDefinitions().special;
    return type == TankType::TYPE_BLUE || type == TankType::TYPE_YELLOW ||
        (type == TankType::TYPE_RED && (patterns.redArcCount > 0 || !patterns.redForwardAnglesDegrees.empty())) ||
        (type == TankType::TYPE_PURPLE && !patterns.purpleAnglesDegrees.empty());
}
std::vector<Bullet> SpecialAttackExecutor::Prepare(const Tank& tank, float dTpressed, float dt,
    std::shared_ptr<const Gameplay::GameplayDefinitions> definitions) {
    std::vector<Bullet> bullets;
    if (!std::isfinite(dTpressed) || !std::isfinite(dt) || dt < 0 ||
        !std::isfinite(tank.x) || !std::isfinite(tank.y) || !std::isfinite(tank.z) ||
        !std::isfinite(tank.rx) || !std::isfinite(tank.ry) || !std::isfinite(tank.rz) ||
        !std::isfinite(tank.rtx) || !std::isfinite(tank.rty) || !std::isfinite(tank.rtz)) return bullets;
    auto CreateBullet = [&](const TankIdentity& owner, float power, TankType primary, TankType secondary,
        int bounces, float input, const Color& a, const Color& b, float x, float y, float z,
        float rx, float ry, float rz, bool special) {
        bullets.emplace_back(owner, power, primary, secondary, bounces, input, a, b, x, y, z,
            rx, ry, rz, special, definitions);
    };
    const float bulletMovRate = definitions->projectile.speed;

    if (tank.GetPrimaryType() == TankType::TYPE_RED)
    {
        // Get colors for this tank
        Color primaryColor = tank.GetPrimaryColor();
        Color secondaryColor = tank.GetSecondaryColor();

        for (int i = 0; i < definitions->special.redArcCount; i++)
        {
            CreateBullet(tank.identity, tank.GetStats().weapon.attack, tank.GetPrimaryType(), tank.GetSecondaryType(), definitions->special.redArcBounces,
                        dTpressed,
                        Color(1.0, 0.0, 0.0), // Red for TYPE_RED bullets
                        Color(0.5, 0.5, 0.5), // Grey secondary
                        tank.x,
                        tank.y + definitions->special.muzzleHeight,
                        tank.z,
                        tank.rtx + tank.rx, tank.rty + tank.ry + i * definitions->special.redArcStepDegrees + definitions->special.redArcStartDegrees, tank.rtz + tank.rz, true);
        }

        for (float angle : definitions->special.redForwardAnglesDegrees) {
            CreateBullet(tank.identity, tank.GetStats().weapon.attack, tank.GetPrimaryType(), tank.GetSecondaryType(), tank.GetStats().weapon.bounces,
                        dTpressed,
                        primaryColor, secondaryColor,
                        tank.x + (dt * bulletMovRate) * std::cos((tank.rty + tank.ry) * DTR),
                        tank.y + definitions->special.muzzleHeight,
                        tank.z + (dt * bulletMovRate) * std::sin((tank.rty + tank.ry) * DTR),
                        tank.rtx + tank.rx, tank.rty + tank.ry + angle, tank.rtz + tank.rz, true);
        }
    }
    if (tank.GetPrimaryType() == TankType::TYPE_BLUE)
    {
        Color primaryColor = tank.GetPrimaryColor();
        Color secondaryColor = tank.GetSecondaryColor();

        if (tank.GetSecondaryType() != TankType::TYPE_RED)
        {
            CreateBullet(tank.identity, tank.GetStats().weapon.attack, tank.GetPrimaryType(), tank.GetSecondaryType(), tank.GetStats().weapon.bounces,
                        dTpressed,
                        primaryColor, secondaryColor,
                        tank.x + (dt * bulletMovRate) * std::cos((tank.rty + tank.ry) * DTR),
                        tank.y + definitions->special.blueCenterHeight,
                        tank.z + (dt * bulletMovRate) * std::sin((tank.rty + tank.ry) * DTR),
                        tank.rtx + tank.rx, tank.rty + tank.ry, tank.rtz + tank.rz, true);
        }

        CreateBullet(tank.identity, tank.GetStats().weapon.attack, tank.GetPrimaryType(), tank.GetSecondaryType(), tank.GetStats().weapon.bounces,
                    dTpressed,
                    primaryColor, secondaryColor,
                    tank.x + (dt * bulletMovRate) * std::cos((tank.rty + tank.ry) * DTR) + definitions->special.blueSideOffset * std::cos((tank.rty + tank.ry + 90) * DTR),
                    tank.y + definitions->special.muzzleHeight,
                    tank.z + (dt * bulletMovRate) * std::sin((tank.rty + tank.ry) * DTR) + definitions->special.blueSideOffset * std::sin((tank.rty + tank.ry + 90) * DTR),
                    tank.rtx + tank.rx, tank.rty + tank.ry, tank.rtz + tank.rz, true);
    }

    if (tank.GetPrimaryType() == TankType::TYPE_YELLOW)
    {
        Color primaryColor = tank.GetPrimaryColor();
        Color secondaryColor = tank.GetSecondaryColor();

        if (tank.GetSecondaryType() != TankType::TYPE_YELLOW)
        {
            CreateBullet(tank.identity, tank.GetStats().weapon.attack, tank.GetPrimaryType(), tank.GetSecondaryType(), definitions->special.yellowBounces,
                        dTpressed,
                        primaryColor, secondaryColor,
                        tank.x + (dt * bulletMovRate) * std::cos((tank.rty + tank.ry) * DTR),
                        tank.y + definitions->special.muzzleHeight,
                        tank.z + (dt * bulletMovRate) * std::sin((tank.rty + tank.ry) * DTR),
                        tank.rtx + tank.rx, tank.rty + tank.ry, tank.rtz + tank.rz, true);
        }

        // Note: This was creating the same bullet twice - likely a bug. Keeping for compatibility.
        CreateBullet(tank.identity, tank.GetStats().weapon.attack, tank.GetPrimaryType(), tank.GetSecondaryType(), definitions->special.yellowBounces,
                    dTpressed,
                    primaryColor, secondaryColor,
                    tank.x + (dt * bulletMovRate) * std::cos((tank.rty + tank.ry) * DTR),
                    tank.y + definitions->special.muzzleHeight,
                    tank.z + (dt * bulletMovRate) * std::sin((tank.rty + tank.ry) * DTR),
                    tank.rtx + tank.rx, tank.rty + tank.ry, tank.rtz + tank.rz, true);
    }

    if (tank.GetPrimaryType() == TankType::TYPE_PURPLE)
    {
        Color primaryColor = tank.GetPrimaryColor();
        Color secondaryColor = tank.GetSecondaryColor();

        for (float angle : definitions->special.purpleAnglesDegrees) {
            CreateBullet(tank.identity, tank.GetStats().weapon.attack, tank.GetPrimaryType(), tank.GetSecondaryType(), tank.GetStats().weapon.bounces,
                        dTpressed,
                        primaryColor, secondaryColor,
                        tank.x + (dt * bulletMovRate) * std::cos((tank.rty + tank.ry) * DTR),
                        tank.y + definitions->special.muzzleHeight,
                        tank.z + (dt * bulletMovRate) * std::sin((tank.rty + tank.ry) * DTR),
                        tank.rtx + tank.rx, tank.rty + tank.ry + angle, tank.rtz + tank.rz, true);
        }
    }

    return bullets;
}
}
