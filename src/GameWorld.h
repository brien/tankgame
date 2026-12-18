#pragma once

#include "Entity.h"
#include "EntityManager.h"
#include "collision/CollisionSystem.h"
#include "combat/CombatSystem.h"
#include "Color.h"
#include "FX.h"
#include "gameplay/GameplayDefinitions.h"
#include <memory>

// Forward declarations for existing classes
class Tank;
class Bullet;
class Item;
enum class TankType;

/**
 * Central game world manager.
 * Owns EntityManager instances for all entity types and coordinates their lifecycle.
 * Handlers now serve as interfaces to GameWorld rather than managing entities directly.
 */
class GameWorld {
public:
    GameWorld();
    explicit GameWorld(Gameplay::GameplayDefinitions definitions);
    ~GameWorld();
    GameWorld(const GameWorld&) = delete;
    GameWorld& operator=(const GameWorld&) = delete;
    
    void SetPlayerManager(class PlayerManager* manager) { playerManager = manager; combatSystem.SetPlayerManager(manager); }
    void Update();
    void Clear();

    // Entity creation interfaces (for handlers to use)
    Tank* CreateTank();
    Bullet* CreateBullet(const TankIdentity& ownerIdentity, float attack, TankType type1, TankType type2, int bounces, float dTpressed, 
                        const Color& primaryColor, const Color& secondaryColor,
                        float x, float y, float z, float rx, float ry, float rz, bool isSpecial = false);
    // Copy a freshly configured projectile without recalculating its damage.
    Bullet* CreateBullet(const Bullet& prototype);
    FX* CreateFX(FxType type, float x, float y, float z, float rx, float ry, float rz, float r, float g, float b, float a);
    FX* CreateFX(FxType type, float x, float y, float z, float dx, float dy, float dz, float rx, float ry, float rz, float r, float g, float b, float a);
    Item* CreateItem(float x, float y, float z, TankType type);
    
    // Tank collision layer management
    void ReregisterTankCollision(Tank* tank);

    // Access for rendering and other systems
    const auto& GetTanks() const { return tanks.GetEntities(); }
    const auto& GetBullets() const { return bullets.GetEntities(); }
    const auto& GetFX() const { return effects.GetEntities(); }
    const auto& GetItems() const { return items.GetEntities(); }
    const std::shared_ptr<const Gameplay::GameplayDefinitions>& GetGameplayDefinitions() const {
        return gameplayDefinitions;
    }

    // Initialize/shutdown systems
    void Initialize();
    void Shutdown();
    
    // System accessors
    CollisionSystem& GetCollisionSystem() { return collisionSystem; }

private:
    class PlayerManager* playerManager = nullptr;
    // Immutable session definitions outlive every entity that consumes them.
    std::shared_ptr<const Gameplay::GameplayDefinitions> gameplayDefinitions;
    EntityManager<Tank> tanks;
    EntityManager<Bullet> bullets;
    EntityManager<FX> effects;
    EntityManager<Item> items;
    
    // Game systems
    CollisionSystem collisionSystem;
    CombatSystem combatSystem;

    Bullet* RegisterBullet(Bullet* bullet);
    void HandleCollisions();
    void HandleItemCollection();
    
    // Event handlers
    void SetupEventHandlers();
    void OnCreateFXEvent(const struct CreateFXEvent& event);
    
    // Helper for updating entities with collision cleanup
    template<typename T>
    void UpdateEntitiesWithCleanup(EntityManager<T>& manager);
};
