#include "CombatSystem.h"
#include "../events/Events.h"
#include "../Bullet.h"
#include "../Tank.h"
#include "../TankHandler.h"
#include "../PlayerManager.h"
#include "../App.h"
#include <cmath>

CombatSystem::~CombatSystem() {
    Shutdown();
}

void CombatSystem::Initialize() {
    Events::GetBus().Unsubscribe(this);
    // Subscribe to collision events
    Events::GetBus().Subscribe<BulletCollisionEvent>([this](const BulletCollisionEvent& event) {
        OnBulletCollision(event);
    }, this);
    
    Events::GetBus().Subscribe<BulletLevelCollisionEvent>([this](const BulletLevelCollisionEvent& event) {
        OnBulletLevelCollision(event);
    }, this);
    
    Events::GetBus().Subscribe<BulletOutOfBoundsEvent>([this](const BulletOutOfBoundsEvent& event) {
        OnBulletOutOfBounds(event);
    }, this);
    
    Events::GetBus().Subscribe<BulletTimeoutEvent>([this](const BulletTimeoutEvent& event) {
        OnBulletTimeout(event);
    }, this);
}

void CombatSystem::Shutdown() {
    Events::GetBus().Unsubscribe(this);
}

void CombatSystem::OnBulletCollision(const BulletCollisionEvent& event) {
    Bullet* bullet = dynamic_cast<Bullet*>(event.bullet);
    Tank* tank = dynamic_cast<Tank*>(event.target);
    
    if (!bullet || !tank) return;
    
    // Determine if it's a player or enemy tank
    bool isPlayer = tank->isPlayer;
    
    CollisionOutcome outcome = CollisionOutcome::Consume;
    if (isPlayer) {
        HandleBulletPlayerCollision(bullet, tank);
    } else {
        outcome = HandleBulletTankCollision(bullet, tank);
    }
    
    if (outcome == CollisionOutcome::Consume) {
        bullet->Kill();
    }
}

void CombatSystem::OnBulletLevelCollision(const BulletLevelCollisionEvent& event) {
    Bullet* bullet = dynamic_cast<Bullet*>(event.bullet);
    if (!bullet) return;
    
    // Delegate to bullet's existing level collision logic for now
    bullet->HandleLevelCollision(event.xMovement, event.zMovement, event.originalAngle);
}

void CombatSystem::OnBulletOutOfBounds(const BulletOutOfBoundsEvent& event) {
    Bullet* bullet = dynamic_cast<Bullet*>(event.bullet);
    if (!bullet) return;

    bullet->Kill();
}

void CombatSystem::OnBulletTimeout(const BulletTimeoutEvent& event) {
    Bullet* bullet = dynamic_cast<Bullet*>(event.bullet);
    if (!bullet) return;

    bullet->Kill();
}

CombatSystem::CollisionOutcome CombatSystem::HandleBulletTankCollision(Bullet* bullet, Tank* tank) {
    const auto& rules = bullet->GetGameplayDefinitions().combat;
    if (tank->identity == bullet->GetOwnerIdentity()) {
        // Self-collision (friendly fire or ricochet)
        if (bullet->GetDT() > bullet->GetGameplayDefinitions().projectile.selfHitDelaySeconds) {
            if (tank->health < tank->GetStats().tank.maxHealth * rules.friendlyResourceThresholdMultiplier) {
                tank->health += bullet->GetPower() / rules.healthReturnDivisor;
            }
        }
        return CollisionOutcome::Consume;
    }
    
    CollisionOutcome outcome = CollisionOutcome::Consume;
    if (tank->health > 0) {
        ApplyTankDamage(tank, bullet->GetPower(), bullet);

        // Special bullet behavior (Blue type keeps going)
        if (bullet->GetOwnerIdentity().IsPlayer() && bullet->GetIsSpecial() && bullet->GetType1() == TankType::TYPE_BLUE) {
            // Blue special bullets don't die on hit, they get stronger
            outcome = CollisionOutcome::Continue;
            bullet->SetPower(bullet->GetPower() + rules.blueSpecialHitPowerBonus);
        }
        
        // Create collision effects
        CreateCollisionEffects(bullet->GetX(), bullet->GetY(), bullet->GetZ(), 
                             bullet->GetR(), bullet->GetG(), bullet->GetB(), tank->ry);
    }
    return outcome;
}

void CombatSystem::HandleBulletPlayerCollision(Bullet* bullet, Tank* player) {
    const auto& rules = bullet->GetGameplayDefinitions().combat;
    if (bullet->GetOwnerIdentity() == player->identity) {
        // Self-collision
        if (bullet->GetDT() > bullet->GetGameplayDefinitions().projectile.selfHitDelaySeconds) {
            App::GetSingleton().soundTask->PlayChannel(3);
            if (player->health < player->GetStats().tank.maxHealth) {
                player->health += bullet->GetPower() / rules.healthReturnDivisor;
            } else if (player->energy < player->GetStats().weapon.maxEnergy) {
                player->energy += bullet->GetPower() / rules.energyReturnDivisor;
            }
        }
        return;
    }
    
    if (bullet->GetOwnerIdentity().IsPlayer() && !App::GetSingleton().gameTask->IsVersusMode()) {
        // Friendly fire in non-versus mode (healing)
        App::GetSingleton().soundTask->PlayChannel(3);
        if (player->health < player->GetStats().tank.maxHealth * rules.friendlyResourceThresholdMultiplier) {
            player->health += bullet->GetPower() / rules.healthReturnDivisor;
        } else if (player->energy < player->GetStats().weapon.maxEnergy * rules.friendlyResourceThresholdMultiplier) {
            player->energy += bullet->GetPower() / rules.energyReturnDivisor;
        }
    } else {
        // Hostile fire
        ApplyTankDamage(player, bullet->GetPower(), bullet);
        
        // Create star effects for player hits
        Events::GetBus().Post(CreateFXEvent(static_cast<int>(FxType::TYPE_STAR), 
            bullet->GetX(), bullet->GetY(), bullet->GetZ(), 0, .01f, 0, 0, player->ry, 90, 
            bullet->GetR(), bullet->GetG(), bullet->GetB(), 1));
        Events::GetBus().Post(CreateFXEvent(static_cast<int>(FxType::TYPE_STAR), 
            bullet->GetX(), bullet->GetY(), bullet->GetZ(), 0, .01f, 2, 0, bullet->GetRY(), 90, 
            bullet->GetR(), bullet->GetG(), bullet->GetB(), 1));
        
        App::GetSingleton().soundTask->PlayChannel(8);
        
    }
}

void CombatSystem::ApplyTankDamage(Tank* tank, float damage, Bullet* source) {
    const float before = tank->alive ? std::max(0.0f, tank->health) : 0;
    tank->health -= damage;
    Special::CombatResult result;
    result.attacker = source->GetOwnerIdentity().IsPlayer() ? source->GetOwnerIdentity().GetPlayerIndex() : -1;
    result.target = tank->identity.GetLegacyId();
    result.hostile = source->GetOwnerIdentity() != tank->identity;
    result.origin = source->GetAttackOrigin();
    result.attackerGeneration = source->GetOwnerGeneration();
    result.actualDamage = std::max(0.0f, std::min(before, damage));
    result.killed = before > 0 && tank->health <= 0;
    if (result.killed && tank->GetSpecialOwner())
        tank->GetSpecialOwner()->ResetSpecial(Special::ResetReason::Death);
    if (players) players->OnCombatResult(result);
    
    // Post damage event
    Events::GetBus().Post(TankDamagedEvent(tank, source, damage, tank->health, tank->health <= 0));
}

void CombatSystem::CreateCollisionEffects(float x, float y, float z, float r, float g, float b, float angle) {
    Events::GetBus().Post(CreateFXEvent(static_cast<int>(FxType::TYPE_SMALL_SQUARE), 
        x, y, z, 0, .01f, 0, 0, angle, 90, r, g, b, 1));
    Events::GetBus().Post(CreateFXEvent(static_cast<int>(FxType::TYPE_SMALL_SQUARE), 
        x, y, z, 0, .01f, 2, 0, angle + 180, 90, r, g, b, 1));
}
