#include "TankDataExtractor.h"
#include "../Player.h"
#include "../Logger.h"

TankRenderData TankDataExtractor::ExtractRenderData(const Tank& tank) {
    TankRenderData data;
    
    // Extract position and rotation
    data.position = Vector3(tank.x, tank.y, tank.z);
    data.bodyRotation = Vector3(tank.rx, tank.ry, tank.rz);
    data.turretRotation = Vector3(tank.rtx, tank.rty, tank.rtz);
    data.targetRotation = tank.rrl;
    
    // Extract health and energy (was: health and charge)
    data.health = tank.health;      // Now correctly maps to health
    data.maxHealth = tank.GetStats().tank.maxHealth;
    data.charge = tank.energy;      // Charge field now represents energy for actions
    data.maxCharge = tank.GetStats().weapon.maxEnergy;
    data.fireCost = tank.GetStats().weapon.fireCost;
    
    // Extract colors
    // Get colors dynamically from tank types
    data.primaryColor = tank.GetPrimaryColor();
    data.secondaryColor = tank.GetSecondaryColor();
    
    // Extract status
    data.alive = tank.alive;
    data.playerId = tank.identity.GetLegacyId();
    data.isPlayer = tank.identity.IsPlayer();
    
    // Extract tank types
    data.type1 = tank.GetPrimaryType();
    data.type2 = tank.GetSecondaryType();
    
    // Extract movement state
    data.grounded = tank.isGrounded;
    data.isJumping = tank.isJumping;
    data.velocity = Vector3(tank.vx, tank.vy, tank.vz);
    
    if (const auto* owner = tank.GetSpecialOwner()) {
        data.specialStatus = owner->GetSpecialStatus();
        data.specialPulse = owner->GetSpecialPresentation().Pulse();
    }
    // Extract special effects data
    
    return data;
}

std::vector<TankRenderData> TankDataExtractor::ExtractPlayerData(
    const std::array<Tank, TankHandler::MAX_PLAYERS>& players,
    int numPlayers) {
    
    std::vector<TankRenderData> renderData;
    
    // Safety: Clamp numPlayers to prevent array bounds errors
    int safeNumPlayers = std::min(numPlayers, static_cast<int>(TankHandler::MAX_PLAYERS));
    if (safeNumPlayers != numPlayers) {
        Logger::Get().WriteWarning("WARNING: TankDataExtractor numPlayers=%d clamped to %d\n", numPlayers, safeNumPlayers);
    }
    
    renderData.reserve(safeNumPlayers);
    
    for (int i = 0; i < safeNumPlayers; ++i) {
        if (players[i].alive) {
            // Validate tank ID before extraction
            int tankId = players[i].identity.GetLegacyId();
            if (tankId >= 0 || tankId < -2) {
                Logger::Get().WriteWarning("WARNING: TankDataExtractor - player %d has invalid id=%d, skipping\n", i, tankId);
                continue;
            }
            
            TankRenderData data = ExtractRenderData(players[i]);
            renderData.push_back(data);
        }
    }
    
    return renderData;
}

std::vector<TankRenderData> TankDataExtractor::ExtractPlayerDataFromPointers(
    const std::array<Tank*, TankHandler::MAX_PLAYERS>& players,
    int numPlayers) {
    
    std::vector<TankRenderData> renderData;
    
    // Safety: Clamp numPlayers to prevent array bounds errors
    int safeNumPlayers = std::min(numPlayers, static_cast<int>(TankHandler::MAX_PLAYERS));
    if (safeNumPlayers != numPlayers) {
        Logger::Get().WriteWarning("WARNING: TankDataExtractor numPlayers=%d clamped to %d\n", numPlayers, safeNumPlayers);
    }
    
    renderData.reserve(safeNumPlayers);
    
    for (int i = 0; i < safeNumPlayers; ++i) {
        if (players[i] && players[i]->alive) {
            TankRenderData data = ExtractRenderData(*players[i]);
            renderData.push_back(data);
        }
    }
    
    return renderData;
}

std::vector<TankRenderData> TankDataExtractor::ExtractEnemyData(const std::vector<Tank>& enemyTanks) {
    std::vector<TankRenderData> renderData;
    renderData.reserve(enemyTanks.size());
    
    for (const auto& tank : enemyTanks) {
        if (tank.alive) {
            renderData.push_back(ExtractRenderData(tank));
        }
    }
    
    return renderData;
}

std::vector<TankRenderData> TankDataExtractor::ExtractEnemyData(const std::vector<const Tank*>& enemyTanks) {
    std::vector<TankRenderData> renderData;
    renderData.reserve(enemyTanks.size());
    
    for (const auto* tank : enemyTanks) {
        if (tank && tank->alive) {
            renderData.push_back(ExtractRenderData(*tank));
        }
    }
    
    return renderData;
}

std::vector<TankRenderData> TankDataExtractor::ExtractAllTankData(
    const std::array<Tank, TankHandler::MAX_PLAYERS>& players,
    const std::vector<Tank>& enemyTanks,
    int numPlayers) {
    
    std::vector<TankRenderData> allRenderData;
    
    // Extract player data
    auto playerData = ExtractPlayerData(players, numPlayers);
    allRenderData.insert(allRenderData.end(), playerData.begin(), playerData.end());
    
    // Extract enemy data
    auto enemyData = ExtractEnemyData(enemyTanks);
    allRenderData.insert(allRenderData.end(), enemyData.begin(), enemyData.end());
    
    return allRenderData;
}
