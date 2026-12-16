#pragma once

#include "Tank.h"
#include "special/SpecialPresentation.h"
#include "InputHandler.h"
#include <memory>
#include <array>

// Forward declarations
class GameWorld;
class InputHandler;

/**
 * Player controller class that manages player-specific state and controls a Tank entity.
 * Separates player concerns (input, scoring, UI) from tank physics/rendering.
 * Players are NOT entities - they are controllers that exist throughout the game session.
 */
class Player {
public:
    Player(int playerIndex, GameWorld* world);
    ~Player();

    // Delete copy operations for clear ownership semantics
    Player(const Player&) = delete;
    Player& operator=(const Player&) = delete;

    // Tanks keep an owning-player reference; player addresses remain stable.
    Player(Player&&) = delete;
    Player& operator=(Player&&) = delete;

    const Gameplay::PlayerRules& GetRules() const;
    float GetSpawnHeight() const { return GetRules().spawnHeight; }

    // === CORE PLAYER PROPERTIES ===
    int GetPlayerIndex() const { return playerIndex; }
    Tank* GetControlledTank() const { return controlledTank; }
    bool HasTank() const { return controlledTank != nullptr; }

    // === TANK CONTROL MANAGEMENT ===
    /**
     * Take control of a tank entity. Updates collision layers and tank properties.
     * @param tank Pointer to tank in GameWorld's EntityManager, or nullptr to release control
     */
    void TakeControlOf(Tank* tank);

    /**
     * Release control of current tank (sets it to AI/enemy control)
     */
    void ReleaseTank();

    /**
     * Create a new tank for this player at specified position
     */
    Tank* CreatePlayerTank(float x, float y, float z);

    // === PLAYER STATE MANAGEMENT ===
    // Game statistics
    int GetScore() const { return score; }
    void AddScore(int points) { score += points; }
    void ResetScore() { score = 0; }

    Special::SpecialController& GetSpecialController() { return specialController; }
    const Special::SpecialController& GetSpecialController() const { return specialController; }
    Special::Status GetSpecialStatus() const;
    void UpdateSpecial(double dt);
    void ResetSpecial(Special::ResetReason reason);
    struct SpecialMetrics {
        double activeSeconds = 0;
        double readySeconds = 0;
        double firstActivationSeconds = -1;
        unsigned activations = 0;
        std::array<unsigned, 5> rejections{{0, 0, 0, 0, 0}};
        Special::ActivationState lastRequest = Special::ActivationState::Charging;
    };
    const SpecialMetrics& GetSpecialMetrics() const { return specialMetrics; }
    void RecordSpecialRequest(Special::ActivationState outcome);
    const Special::SpecialPresentation& GetSpecialPresentation() const { return specialPresentation; }
    const char* GetSpecialInputHint() const { return inputHandler ? inputHandler->SpecialHint() : "Special"; }

    // Match statistics
    int GetWins() const { return wins; }
    void AddWin() { wins++; }
    void ResetWins() { wins = 0; }

    // === INPUT HANDLING ===
    /**
     * Process input and control the tank accordingly.
     * Called by PlayerManager during input processing.
     */
    void HandleInput();

    /**
     * Set the input handler for this player (keyboard, controller, etc.)
     */
    void SetInputHandler(std::unique_ptr<InputHandler> handler);

    // === GAME WORLD INTERACTIONS ===
    /**
     * Check for item collisions and apply effects.
     * Only player-controlled tanks can pickup items.
     */
    void CheckItemCollisions();

    /**
     * Update player input, pickups, and special feedback each frame
     */
    void Update();

    // === RESPAWN AND LIFECYCLE ===
    /**
     * Handle player tank death - manages respawn logic
     */
    void OnTankDestroyed();

    /**
     * Respawn player tank at appropriate location
     */
    void Respawn();

    // === DIFFICULTY AND SETTINGS ===
    void ApplyDifficultySettings(int difficulty);

private:
    // Player identification
    int difficulty = 2; // Stored even before the first tank is created.
    int playerIndex;           // 0 or 1 for player 1/2
    GameWorld* gameWorld;      // Reference to game world for tank creation/management

    // Tank control
    Tank* controlledTank = nullptr;  // Pointer to controlled tank in GameWorld EntityManager

    TankType savedType1;
    TankType savedType2;

    // Player statistics
    int score = 0;
    int wins = 0;

    Special::SpecialController specialController;
    Special::SpecialPresentation specialPresentation;
    SpecialMetrics specialMetrics;

    // Input handling
    std::unique_ptr<InputHandler> inputHandler;

    // Helper methods
    void RememberTankTypes();
    void ApplyItemEffect(const class Item* item);
    void SetupTankForPlayer(Tank* tank);
};
