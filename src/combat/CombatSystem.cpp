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
    
    // Reset combo if it's a player bullet
    if (bullet->GetOwnerIdentity().IsPlayer()) {
        ResetPlayerCombo(bullet->GetOwnerIdentity().GetPlayerIndex());
    }
    
    bullet->Kill();
}

void CombatSystem::OnBulletTimeout(const BulletTimeoutEvent& event) {
    Bullet* bullet = dynamic_cast<Bullet*>(event.bullet);
    if (!bullet) return;
    
    // Reset combo if it's a player bullet
    if (bullet->GetOwnerIdentity().IsPlayer()) {
        ResetPlayerCombo(bullet->GetOwnerIdentity().GetPlayerIndex());
    }
    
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
        
        // Update combos if bullet is from a player
        if (bullet->GetOwnerIdentity().IsPlayer()) {
            int playerIndex = bullet->GetOwnerIdentity().GetPlayerIndex();
            UpdatePlayerCombos(playerIndex, tank, bullet);
        }
        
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
        
        // Update attacker combos
        if (bullet->GetOwnerIdentity().IsEnemy()) {  // Enemy bullet hit player
            // Could implement enemy combo system here if needed
        }
    }
}

void CombatSystem::ApplyTankDamage(Tank* tank, float damage, Bullet* source) {
    tank->health -= damage;
    
    // Post damage event
    Events::GetBus().Post(TankDamagedEvent(tank, source, damage, tank->health, tank->health <= 0));
}

void CombatSystem::UpdatePlayerCombos(int playerIndex, Tank* target, Bullet* bullet) {
    const auto& rules = bullet->GetGameplayDefinitions().combat;
    // Safety: Validate playerIndex bounds for TankHandler arrays (size 2)
    if (playerIndex < 0 || playerIndex >= 2) {
        Logger::Get().WriteWarning("WARNING: UpdatePlayerCombos - invalid playerIndex=%d\n", playerIndex);
        return;
    }
    
    TANKGAME_LOG_DEBUG("CombatSystem::UpdatePlayerCombos - playerIndex=%d, bulletId=%d, targetHealth=%.2f\n",
                       playerIndex, bullet->GetTankId(), target->health);
    
    // Get player from PlayerManager
    Player* player = App::GetSingleton().gameTask->GetPlayerManager()->GetPlayer(playerIndex);
    if (!player) {
        Logger::Get().WriteWarning("WARNING: UpdatePlayerCombos - no player found for index=%d\n", playerIndex);
        return;
    }
    
    // Increment hit combo
    player->IncrementHitCombo();
    
    // Add to combo based on hit streak
    float comboBonus = static_cast<float>(player->GetHitCombo()) / rules.hitComboDivisor;
    player->AddCombo(comboBonus, player->GetComboNumber());
    
    if (target->health <= 0) {
        // Tank was killed - get player tank for position
        Tank* playerTank = player->GetControlledTank();
        if (!playerTank) return; // No player tank available
        
        float distx = bullet->GetX() - playerTank->x;
        float distz = bullet->GetZ() - playerTank->z;
        float dist = std::sqrt(distx * distx + distz * distz);
        
        // Combo bonuses based on conditions
        if (player->GetHitCombo() > rules.streakThreshold) {
            player->AddCombo(player->GetComboNumber() / rules.streakComboDivisor, player->GetComboNumber());
            playerTank->bonus = 23;
            playerTank->bonusTime = 0;
            Events::GetBus().Post(CreateFXEvent(static_cast<int>(FxType::TYPE_SMALL_SQUARE),
                playerTank->x, playerTank->y, playerTank->z,
                0, .01f, 0, 0, 0, 90, 0.5f, 0.5f, 0, 1));
        }
        
        if (dist > rules.distanceThreshold) {
            player->AddCombo(dist / rules.distanceComboDivisor, player->GetComboNumber());
            playerTank->bonus = 21;
            playerTank->bonusTime = 0;
            Events::GetBus().Post(CreateFXEvent(static_cast<int>(FxType::TYPE_SMALL_SQUARE),
                playerTank->x, playerTank->y, playerTank->z,
                0, .01f, 0, 0, 0, 90, 0, 1, 1, 1));
        }
        
        if (bullet->GetBounces() > 0 && bullet->GetDT() < rules.bounceBonusMaxAgeSeconds) {
            player->AddCombo(rules.bounceBonusBase + bullet->GetDT() / rules.bounceAgeDivisor, player->GetComboNumber());
            playerTank->bonus = 22;
            playerTank->bonusTime = 0;
            Events::GetBus().Post(CreateFXEvent(static_cast<int>(FxType::TYPE_SMALL_SQUARE),
                playerTank->x, playerTank->y, playerTank->z,
                0, .01f, 0, 0, 0, 90, 0.5f, 0.5f, 0, 1));
        }
        
        // Add kill bonus
        float currentCombo = player->GetCombo();
        player->AddCombo(rules.killBonus / (currentCombo / rules.killComboDivisor + 1.0f), player->GetComboNumber());
        
        // Update special charge if combo is higher
        if (player->GetCombo() > player->GetSpecialCharge()) {
            player->SetSpecialCharge(player->GetCombo());
        }
        
        // Increment combo number (kill count)
        player->AddCombo(0, player->GetComboNumber() + 1);
    }
}

void CombatSystem::CreateCollisionEffects(float x, float y, float z, float r, float g, float b, float angle) {
    Events::GetBus().Post(CreateFXEvent(static_cast<int>(FxType::TYPE_SMALL_SQUARE), 
        x, y, z, 0, .01f, 0, 0, angle, 90, r, g, b, 1));
    Events::GetBus().Post(CreateFXEvent(static_cast<int>(FxType::TYPE_SMALL_SQUARE), 
        x, y, z, 0, .01f, 2, 0, angle + 180, 90, r, g, b, 1));
}

void CombatSystem::ResetPlayerCombo(int playerIndex) {
    if (playerIndex < 0 || playerIndex >= 4) return;
    Player* player = App::GetSingleton().gameTask->GetPlayerManager()->GetPlayer(playerIndex);
    if (player) {
        player->ResetHitCombo();
    }
}
