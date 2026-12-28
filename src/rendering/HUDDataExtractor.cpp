#include "HUDDataExtractor.h"
#include "../Tank.h"
#include "../TankHandler.h"
#include "../PlayerManager.h"
#include "../App.h"
#include "../GlobalTimer.h"
#include "RenderData.h"

#include <cmath>
#include <array>

HUDRenderData HUDDataExtractor::ExtractPlayerHUD(const Tank& player, int playerId) {
    HUDRenderData hudData;
    
    // Basic player information
    hudData.playerId = playerId;
    hudData.playerPosition = Vector3(player.x, player.y, player.z);
    hudData.playerRotation = Vector3(player.rx, player.ry + player.rty, player.rz);
    
    // === REFACTORED: Clear health vs energy distinction ===
    // Health data (survival)
    hudData.health = player.health;           // Now properly using health field
    hudData.maxHealth = player.GetStats().tank.maxHealth;     // Now properly using maxHealth field
    
    // Energy data (actions)
    hudData.energy = player.energy;           // Now properly using energy field (was charge)
    hudData.maxEnergy = player.GetStats().weapon.maxEnergy;     // Now properly using maxEnergy field (was maxCharge)
    hudData.fireCost = player.GetStats().weapon.fireCost;
    
    // Calculate firing ability (energy-based)
    hudData.canFire = (player.energy >= player.GetStats().weapon.fireCost);
    
    ExtractSpecialData(player, playerId, hudData);
    
    // Set HUD colors based on player state
    SetHUDColors(player, hudData);
    
    // Extract performance data
    ExtractPerformanceData(hudData);
    
    // Calculate targeting animation time
    hudData.targetingAnimationTime = CalculateTargetingAnimationTime();
    
    // Set visibility flags based on game state
    hudData.showTargeting = true;
    hudData.showHealthBar = true;
    hudData.showEnergyBar = true;
    hudData.showSpecialMeter = true;
    hudData.showFPSCounter = true;
    
    // Debug mode detection
    if (App::GetSingleton().gameTask) {
        hudData.showDebugInfo = App::GetSingleton().gameTask->IsDebugMode();
    }
    
    return hudData;
}

std::vector<HUDRenderData> HUDDataExtractor::ExtractAllPlayerHUDs(
    const std::array<Tank*, 2>& playerTanks, int numPlayers) {
    
    std::vector<HUDRenderData> playerHUDs;
    playerHUDs.reserve(numPlayers);
    
    for (int i = 0; i < numPlayers && i < 2; ++i) {
        if (playerTanks[i]) {  // Check for valid pointer
            playerHUDs.push_back(ExtractPlayerHUD(*playerTanks[i], i));
        }
    }
    
    return playerHUDs;
}

UIRenderData HUDDataExtractor::ExtractCompleteUIData(
    const PlayerManager& playerMgr,
    bool gameStarted,
    bool isPaused,
    bool showMenu,
    int menuState,
    bool showDebug) {
    
    UIRenderData uiData;
    
    // Extract player HUD data from PlayerManager
    uiData.playerHUDs = ExtractAllPlayerHUDs(playerMgr.GetPlayerTanks(), playerMgr.GetNumPlayers());
    uiData.numPlayers = playerMgr.GetNumPlayers();
    
    // Extract menu data
    uiData.menu = ExtractMenuData(menuState, showMenu);
    
    // Extract debug data
    uiData.debug = ExtractDebugData(showDebug);
    
    // Set global UI state
    uiData.gameStarted = gameStarted;
    uiData.isPaused = isPaused;
    
    return uiData;
}

MenuRenderData HUDDataExtractor::ExtractMenuData(int menuState, bool isVisible) {
    MenuRenderData menuData;
    
    menuData.isVisible = isVisible;
    menuData.selectedOption = menuState; // menuState indicates which option is selected
    
    // Set up the tank game menu options based on the original DrawMenu logic
    menuData.type = MenuType::MAIN_MENU; // For now, assume main menu
    
    // Based on the original menu system, there are 3 options (0, 1, 2)
    // Match GameTask::HandleMenuState: these select modes, not settings/exit.
    menuData.menuOptions = {"Single player", "Co-op", "Versus", "Settings"};
    menuData.optionEnabled = {true, true, true, true};
    menuData.numOptions = 4;
    
    // Ensure selected option is within bounds
    if (menuData.selectedOption < 0) {
        menuData.selectedOption = 0;
    } else if (menuData.selectedOption >= menuData.numOptions) {
        menuData.selectedOption = menuData.numOptions - 1;
    }
    
    // Set colors based on the original menu appearance
    menuData.backgroundColor = Vector3(0.0f, 0.0f, 0.1f);    // Dark background
    menuData.selectedColor = Vector3(0.0f, 1.0f, 1.0f);      // Cyan for selected (line)
    menuData.normalColor = Vector3(0.5f, 0.5f, 0.5f);        // Gray for normal
    menuData.disabledColor = Vector3(0.3f, 0.3f, 0.3f);      // Darker gray for disabled
    
    // Menu selection fill color (from original: glColor4f(0.0f,0.4f,0.4f, 0.1f))
    menuData.fadeAlpha = 1.0f;
    menuData.selectionAnimationTime = 0.0f; // TODO: Add animation if needed
    
    return menuData;
}

MenuRenderData HUDDataExtractor::ExtractSettingsMenuData(const GameSettings& settings,
                                                          int selectedOption, bool isVisible,
                                                          const std::string& status)
{
    MenuRenderData data = ExtractMenuData(0, isVisible);
    data.type = MenuType::SETTINGS_MENU;
    data.selectedOption = std::max(0, std::min(selectedOption, 4));
    const char* difficulties[] = {"Easy", "Normal", "Hard"};
    data.menuOptions = {
        std::string("Fullscreen: ") + (settings.fullscreen ? "On" : "Off"),
        "Resolution: " + std::to_string(settings.width) + "x" + std::to_string(settings.height),
        std::string("Difficulty: ") + difficulties[std::max(0, std::min(settings.difficulty, 2))],
        std::string("Sound: ") + (settings.soundEnabled ? "On" : "Off"),
        "Back"
    };
    if (!status.empty()) data.menuOptions.push_back(status);
    data.optionEnabled.assign(data.menuOptions.size(), true);
    data.numOptions = static_cast<int>(data.menuOptions.size());
    return data;
}

MenuRenderData HUDDataExtractor::ExtractPauseMenuData(bool isVisible)
{
    MenuRenderData data = ExtractMenuData(0, isVisible);
    data.type = MenuType::PAUSE_MENU;
    data.menuOptions = {"Paused", "Enter: Resume", "S: Settings", "Esc: Main menu"};
    data.optionEnabled.assign(data.menuOptions.size(), true);
    data.numOptions = static_cast<int>(data.menuOptions.size());
    return data;
}

DebugRenderData HUDDataExtractor::ExtractDebugData(bool showDebug) {
    DebugRenderData debugData;
    
    debugData.showDebugInfo = showDebug;
    debugData.showPerformanceStats = showDebug;
    debugData.showRenderStats = showDebug;
    
    if (showDebug) {
        // Extract performance metrics
        debugData.frameTime = GlobalTimer::dT * 1000.0f; // Convert to milliseconds
        debugData.averageFPS = 1.0f / GlobalTimer::dT;
        
        // Submission totals are supplied by the pipeline at presentation time.
    }
    
    return debugData;
}

Vector3 HUDDataExtractor::CalculateTargetingDirection(const Tank& player) {
    // Calculate targeting direction based on tank rotation
    float angle = (player.ry + player.rty) * (M_PI / 180.0f); // Convert to radians
    float distance = 32.0f; // Targeting line length
    
    return Vector3(
        player.x + distance * cos(angle),
        player.y + 0.1f, // Slightly above ground
        player.z + distance * sin(angle)
    );
}

float HUDDataExtractor::CalculateTargetingAnimationTime() {
    // Create animated stipple pattern for targeting line
    static int animationCounter = 1;
    
    if (animationCounter > 60000) {
        animationCounter = 1;
    }
    
    animationCounter *= 2;
    return static_cast<float>(animationCounter);
}

void HUDDataExtractor::SetHUDColors(const Tank& player, HUDRenderData& hudData) {
    // Health bar color changes based on health percentage
    float healthPercent = hudData.health / hudData.maxHealth;
    
    if (healthPercent > 0.7f) {
        hudData.healthColor = Vector3(0.4f, 1.0f, 0.4f); // Green for high health
    } else if (healthPercent > 0.3f) {
        hudData.healthColor = Vector3(1.0f, 1.0f, 0.4f); // Yellow for medium health
    } else {
        hudData.healthColor = Vector3(1.0f, 0.4f, 0.4f); // Red for low health
    }
    
    // Energy bar color (blue-cyan scheme for action energy)
    float energyPercent = hudData.energy / hudData.maxEnergy;
    hudData.energyColor = Vector3(0.2f, 0.6f + 0.4f * energyPercent, 1.0f);
    
    // Targeting line color
    hudData.targetingColor = Vector3(1.0f, 0.0f, 0.0f);
    
    hudData.specialColor = Vector3(0.5f,
        hudData.maxSpecialCharge > 0 ? hudData.special / hudData.maxSpecialCharge : 0, 1.0f);
}

void HUDDataExtractor::ExtractPerformanceData(HUDRenderData& hudData) {
    // Extract current FPS and delta time
    hudData.currentFPS = 1.0f / GlobalTimer::dT;
    hudData.deltaTime = GlobalTimer::dT;
    
    // Clamp FPS to reasonable range for display
    if (hudData.currentFPS > 999.0f) {
        hudData.currentFPS = 999.0f;
    }
}

void HUDDataExtractor::ExtractSpecialData(const Tank& tank, int, HUDRenderData& data) {
    const auto* owner = tank.GetSpecialOwner();
    if (owner) {
        data.specialStatus = owner->GetSpecialStatus();
        data.specialPulse = owner->GetSpecialPresentation().Pulse();
        data.specialFeedback = owner->GetSpecialPresentation().Feedback();
        data.specialLabel = Special::SpecialPresentation::StateLabel(data.specialStatus, owner->GetSpecialInputHint());
        data.specialRule = Special::SpecialPresentation::RuleLabel(data.specialStatus);
    }
    data.special = data.specialStatus.progress;
    data.hasSpecialAvailable = data.specialStatus.state == Special::ActivationState::Ready;
}
