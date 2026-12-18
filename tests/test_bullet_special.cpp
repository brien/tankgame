#include <gtest/gtest.h>
#include <cmath>
#include "App.h"
#include "Bullet.h"
#include "LevelHandler.h"
#include "events/Events.h"

class BulletSpecialTest : public ::testing::Test {
protected:
    App app;
    GameTask task;
    SoundTask sound;
    GameWorld world;
    float oldDT = GlobalTimer::dT;

    void SetUp() override {
        Events::GetBus().Clear();
        app.gameTask = &task;
        app.soundTask = &sound;
        sound.disable = true;
        GlobalTimer::dT = 0.01f;
        LevelHandler::Create();
        // Load(nullptr) initializes floating blocks as well as terrain without assets.
        LevelHandler::GetSingleton().Load(nullptr);
        LevelHandler::GetSingleton().Flatten(0);
        world.Initialize();
        task.GetPlayerManager()->Initialize(&world);
        task.GetPlayerManager()->SetNumPlayers(2);
    }
    void TearDown() override {
        Events::GetBus().Clear();
        task.GetPlayerManager()->Shutdown();
        world.Clear();
        world.Shutdown();
        LevelHandler::Destroy();
        GlobalTimer::dT = oldDT;
    }
    Bullet* Shot(TankType primary, TankType secondary, bool special = true,
                 int player = 0, int bounces = 4, float pressed = 1) {
        return world.CreateBullet(player < 0 ? TankIdentity::Enemy(5) : TankIdentity::Player(player),
            200, primary, secondary, bounces, pressed, Color(1, 1, 0), Color(0.2f, 0.3f, 0.4f),
            30, 2, 30, 0, 30, 0, special);
    }
    void Hit(Bullet* bullet, Tank* target) {
        Events::GetBus().Publish(BulletCollisionEvent(bullet, target, 30, 2, 30));
    }
};

TEST_F(BulletSpecialTest, FreshPlayerAndRespawnCanKillEnemyWithoutPickups) {
    for (int p = 0; p < 2; ++p) {
        auto* player = task.GetPlayerManager()->GetPlayer(p);
        for (int spawn = 0; spawn < 2; ++spawn) {
            SCOPED_TRACE(p);
            SCOPED_TRACE(spawn);
            Tank* tank = player->CreatePlayerTank(30, 2, 30);
            ASSERT_NE(tank, nullptr);
            tank->fireTimer = tank->GetStats().weapon.fireIntervalSeconds + 1;
            const size_t before = world.GetBullets().size();
            tank->Fire(1);
            ASSERT_EQ(world.GetBullets().size(), before + 1);
            auto* bullet = world.GetBullets().back().get();
            EXPECT_FALSE(bullet->GetIsSpecial());
            EXPECT_FLOAT_EQ(bullet->GetPower(), 200);

            Tank enemy;
            enemy.Init();
            enemy.identity = TankIdentity::Enemy(10);
            Hit(bullet, &enemy);
            EXPECT_LE(enemy.health, 0);
            EXPECT_FALSE(bullet->IsAlive());
            tank->alive = false;
            player->ReleaseTank();
        }
    }
}

TEST_F(BulletSpecialTest, FiringPatternsChargeAndCooldown) {
    Tank* tanks[2] = {world.CreateTank(), world.CreateTank()};
    for (int p = 0; p < 2; ++p) {
        tanks[p]->SetGameWorld(&world);
        tanks[p]->alive = true;
        tanks[p]->x = tanks[p]->z = 30;
        tanks[p]->y = 2;
        task.GetPlayerManager()->GetPlayer(p)->TakeControlOf(tanks[p]);
    }
    for (int p = 0; p < 2; ++p) {
        auto* player = task.GetPlayerManager()->GetPlayer(p);
        Tank& tank = *tanks[p];
        for (auto primary : {TankType::TYPE_RED, TankType::TYPE_BLUE, TankType::TYPE_YELLOW, TankType::TYPE_PURPLE}) {
            for (auto secondary : {TankType::TYPE_GREY, TankType::TYPE_RED, TankType::TYPE_BLUE, TankType::TYPE_YELLOW, TankType::TYPE_PURPLE}) {
                SCOPED_TRACE(static_cast<int>(primary));
                SCOPED_TRACE(static_cast<int>(secondary));
                tank.SetType(primary, secondary);
                tank.energy = 1000;
                tank.fireTimer = tank.GetStats().weapon.fireIntervalSeconds + 1;
                size_t start = world.GetBullets().size();
                tank.Fire(1);
                ASSERT_EQ(world.GetBullets().size(), start + 1);
                EXPECT_FALSE(world.GetBullets().back()->GetIsSpecial());
                EXPECT_FLOAT_EQ(tank.energy, 1000 - tank.GetStats().weapon.fireCost);
                tank.fireTimer = tank.GetStats().weapon.fireIntervalSeconds + 1;
                player->GetSpecialController().Grant(1);
                start = world.GetBullets().size();
                tank.Special(1);
                size_t count = primary == TankType::TYPE_RED ? 13 : primary == TankType::TYPE_PURPLE ? 4 :
                    primary == TankType::TYPE_BLUE ? (secondary == TankType::TYPE_RED ? 1 : 2) :
                    (secondary == TankType::TYPE_YELLOW ? 1 : 2);
                ASSERT_EQ(world.GetBullets().size(), start + count);
                for (size_t i = start; i < start + count; ++i) {
                    EXPECT_TRUE(world.GetBullets()[i]->GetIsSpecial());
                    EXPECT_EQ(world.GetBullets()[i]->GetOwnerIdentity(), TankIdentity::Player(p));
                }
                EXPECT_FLOAT_EQ(player->GetSpecialStatus().progress, 0);
                EXPECT_FLOAT_EQ(tank.fireTimer, 0);
                tank.Special(1);
                tank.Fire(1);
                EXPECT_EQ(world.GetBullets().size(), start + count);
                tank.fireTimer = tank.GetStats().weapon.fireIntervalSeconds + 1;
                player->GetSpecialController().Reset(Special::ResetReason::NewSession);
                tank.Special(1);
                EXPECT_EQ(world.GetBullets().size(), start + count);
            }
        }
    }
    for (int p = 0; p < 2; ++p) task.GetPlayerManager()->GetPlayer(p)->ReleaseTank();
}

TEST_F(BulletSpecialTest, NormalEnergyCostDoesNotChangeActivationUnits) {
    auto* player = task.GetPlayerManager()->GetPlayer(0);
    Tank* tank = player->CreatePlayerTank(30, 2, 30);
    ASSERT_NE(tank, nullptr);
    tank->SetType(TankType::TYPE_BLUE, TankType::TYPE_BLUE);
    ASSERT_FLOAT_EQ(tank->GetStats().weapon.fireCost, 100);
    tank->fireTimer = 1;
    tank->energy = 99;
    const auto before = world.GetBullets().size();
    tank->Fire(1);
    EXPECT_EQ(world.GetBullets().size(), before);
    EXPECT_FLOAT_EQ(tank->energy, 99);
    tank->energy = 100;
    tank->Fire(1);
    EXPECT_EQ(world.GetBullets().size(), before + 1);
    EXPECT_FLOAT_EQ(tank->energy, 0);

    tank->fireTimer = 1;
    player->GetSpecialController().Grant(.99);
    tank->Special(1);
    EXPECT_EQ(world.GetBullets().size(), before + 1);
    player->GetSpecialController().Grant(.01);
    tank->Special(1);
    EXPECT_GT(world.GetBullets().size(), before + 1);
    EXPECT_FLOAT_EQ(player->GetSpecialStatus().progress, 0);
    EXPECT_FLOAT_EQ(tank->energy, 0);
}

TEST_F(BulletSpecialTest, BluePiercesEnemiesUsingPowerBeforeIncrease) {
    for (int p = 0; p < 2; ++p) {
        auto* bullet = Shot(TankType::TYPE_BLUE, TankType::TYPE_GREY, true, p);
        Tank first, second;
        first.identity = TankIdentity::Enemy(10);
        second.identity = TankIdentity::Enemy(11);
        first.health = second.health = 1000;
        Hit(bullet, &first);
        EXPECT_FLOAT_EQ(first.health, 800);
        EXPECT_TRUE(bullet->IsAlive());
        EXPECT_FLOAT_EQ(bullet->GetPower(), 300);
        Hit(bullet, &second);
        EXPECT_FLOAT_EQ(second.health, 700);
        EXPECT_TRUE(bullet->IsAlive());
        EXPECT_FLOAT_EQ(bullet->GetPower(), 400);
    }
}

TEST_F(BulletSpecialTest, BlueDoesNotPierceOrdinaryEnemyOrPlayerContacts) {
    Tank target;
    target.identity = TankIdentity::Enemy(10);
    target.health = 1000;
    for (auto bullet : {Shot(TankType::TYPE_BLUE, TankType::TYPE_GREY, false),
                        Shot(TankType::TYPE_BLUE, TankType::TYPE_GREY, true, -1)}) {
        Hit(bullet, &target);
        EXPECT_FALSE(bullet->IsAlive());
        EXPECT_FLOAT_EQ(bullet->GetPower(), 200);
    }
    target.isPlayer = true;
    for (int p = 0; p < 2; ++p) {
        target.identity = TankIdentity::Player(p);
        auto* bullet = Shot(TankType::TYPE_BLUE, TankType::TYPE_GREY);
        Hit(bullet, &target);
        EXPECT_FALSE(bullet->IsAlive());
        EXPECT_FLOAT_EQ(bullet->GetPower(), 200);
    }
}

TEST_F(BulletSpecialTest, PurpleAccelerationPreservesSignAndOrdinaryMotion) {
    for (float pressed : {-1.0f, 0.0f, 1.0f}) {
        for (bool special : {false, true}) {
            auto* bullet = Shot(TankType::TYPE_PURPLE, TankType::TYPE_GREY, special, 0, 4, pressed);
            float speed = 320 * pressed;
            for (int step = 0; step < 2; ++step) {
                float angle = bullet->GetRY();
                if (special) speed += pressed < 0 ? -10 : 10;
                bullet->Update();
                EXPECT_NEAR(bullet->GetRY(), angle + 0.01f * speed, 0.0001f);
            }
        }
    }
}

namespace {
void ExpectColor(const Color& actual, const Color& expected) {
    EXPECT_FLOAT_EQ(actual.r, expected.r);
    EXPECT_FLOAT_EQ(actual.g, expected.g);
    EXPECT_FLOAT_EQ(actual.b, expected.b);
    EXPECT_FLOAT_EQ(actual.a, expected.a);
}
}

TEST_F(BulletSpecialTest, YellowChildrenPreserveEveryCombinationForBothPlayers) {
    for (int p = 0; p < 2; ++p) {
        for (auto secondary : {TankType::TYPE_RED, TankType::TYPE_BLUE, TankType::TYPE_YELLOW, TankType::TYPE_GREY, TankType::TYPE_PURPLE}) {
            SCOPED_TRACE(p);
            SCOPED_TRACE(static_cast<int>(secondary));
            auto* parent = Shot(TankType::TYPE_YELLOW, secondary, true, p);
            float initialPower = parent->GetPower();
            const size_t count = secondary == TankType::TYPE_RED ? 20 : secondary == TankType::TYPE_BLUE ? 2 : 1;
            for (int bounce = 0; bounce < 4; ++bounce) {
                const size_t start = world.GetBullets().size();
                // Simulate crossing an X cell boundary. The handler rewinds movement.
                float originalAngle = parent->GetRY();
                parent->HandleLevelCollision(1, 0, originalAngle);
                ASSERT_EQ(world.GetBullets().size(), start + count);
                float power = initialPower * (secondary == TankType::TYPE_YELLOW ? 2 : 1.5f);
                EXPECT_FLOAT_EQ(parent->GetPower(), power);
                for (size_t i = 0; i < count; ++i) {
                    auto* child = world.GetBullets()[start + i].get();
                    EXPECT_EQ(child->GetOwnerIdentity(), TankIdentity::Player(p));
                    EXPECT_TRUE(child->IsAlive());
                    EXPECT_FALSE(child->GetIsSpecial());
                    EXPECT_FLOAT_EQ(child->GetDT(), 0);
                    EXPECT_FLOAT_EQ(child->GetPower(), secondary == TankType::TYPE_PURPLE ? power * 2 : power);
                    bool grey = secondary == TankType::TYPE_YELLOW || secondary == TankType::TYPE_GREY;
                    EXPECT_EQ(child->GetType1(), grey ? TankType::TYPE_GREY : secondary == TankType::TYPE_RED ? TankType::TYPE_RED : TankType::TYPE_YELLOW);
                    EXPECT_EQ(child->GetType2(), grey ? TankType::TYPE_GREY : secondary);
                    EXPECT_EQ(child->GetBounces(), secondary == TankType::TYPE_RED ? 0 : secondary == TankType::TYPE_PURPLE ? 16 : 4);
                    EXPECT_FLOAT_EQ(child->GetRY(), secondary == TankType::TYPE_RED ? i * 18 : grey ? -originalAngle : parent->GetRY());
                    EXPECT_FLOAT_EQ(child->GetRX(), parent->GetRX());
                    EXPECT_FLOAT_EQ(child->GetRZ(), parent->GetRZ());
                    EXPECT_FLOAT_EQ(child->GetY(), parent->GetY());
                    float offset = secondary == TankType::TYPE_BLUE ? 0.2f + i * 0.2f + bounce * 0.2f : 0;
                    float radians = (parent->GetRY() + 90) * 3.14159265358979323846f / 180;
                    EXPECT_NEAR(child->GetX(), parent->GetX() + offset * std::cos(radians), 0.0001f);
                    EXPECT_NEAR(child->GetZ(), parent->GetZ() + offset * std::sin(radians), 0.0001f);
                    ExpectColor(child->GetPrimaryColor(), secondary == TankType::TYPE_RED ? Color(1, 0, 0) : parent->GetPrimaryColor());
                    ExpectColor(child->GetSecondaryColor(), secondary == TankType::TYPE_RED ? Color(1, 0, 0) : parent->GetSecondaryColor());
                    float angle = child->GetRY();
                    child->Update();
                    EXPECT_NEAR(child->GetRY(), angle + (secondary == TankType::TYPE_PURPLE ? 0.1f : 0), 0.0001f);
                    // Every child starts with its full bounce allowance, even on later parent bounces.
                    for (int n = 0; n < child->GetBounces(); ++n) {
                        child->HandleLevelCollision(0, 0, child->GetRY());
                        EXPECT_TRUE(child->IsAlive());
                        EXPECT_EQ(world.GetBullets().size(), start + count);
                    }
                    // Exhaustion creates wall FX through the child's attached world.
                    child->HandleLevelCollision(1, 0, child->GetRY());
                    EXPECT_FALSE(child->IsAlive());
                    EXPECT_EQ(world.GetBullets().size(), start + count);
                }
            }
            size_t total = world.GetBullets().size();
            parent->HandleLevelCollision(1, 0, parent->GetRY());
            EXPECT_FALSE(parent->IsAlive());
            EXPECT_EQ(world.GetBullets().size(), total);
            Events::GetBus().Clear();
            world.Clear();
        }
    }
}

TEST_F(BulletSpecialTest, YellowOnlySplitsPlayerSpecialsWithBouncesRemaining) {
    for (auto* bullet : {Shot(TankType::TYPE_YELLOW, TankType::TYPE_RED, false),
                         Shot(TankType::TYPE_YELLOW, TankType::TYPE_RED, true, -1),
                         Shot(TankType::TYPE_YELLOW, TankType::TYPE_RED, true, 0, 0),
                         Shot(TankType::TYPE_RED, TankType::TYPE_YELLOW)}) {
        size_t count = world.GetBullets().size();
        bullet->HandleLevelCollision(1, 0, 30);
        EXPECT_EQ(world.GetBullets().size(), count);
    }
}

TEST_F(BulletSpecialTest, QueuedWallCollisionSpawnsBeforeUpdateAndCleansUpChildren) {
    for (int p = 0; p < 2; ++p) {
        for (auto secondary : {TankType::TYPE_RED, TankType::TYPE_BLUE, TankType::TYPE_YELLOW, TankType::TYPE_GREY, TankType::TYPE_PURPLE}) {
            auto& level = LevelHandler::GetSingleton();
            level.SetTerrainHeight(31, 30, 5);
            auto* parent = world.CreateBullet(TankIdentity::Player(p), 200, TankType::TYPE_YELLOW,
                secondary, 4, 0, Color(1, 1, 0), Color(0, 0, 1), 30.8f, 2, 30.5f, 0, 0, 0, true);
            world.Update();
            ASSERT_EQ(world.GetBullets().size(), 1u);
            EXPECT_GT(parent->GetX(), 31);
            Events::ProcessQueuedEvents(); // Same ordering as GameTask::HandlePlayingState.
            const size_t count = secondary == TankType::TYPE_RED ? 20 : secondary == TankType::TYPE_BLUE ? 2 : 1;
            ASSERT_EQ(world.GetBullets().size(), 1 + count);
            EXPECT_NEAR(parent->GetX(), 30.8f, 0.0001f);
            for (size_t i = 1; i <= count; ++i) EXPECT_FLOAT_EQ(world.GetBullets()[i]->GetDT(), 0);
            level.SetTerrainHeight(31, 30, 0);
            world.Update();
            for (size_t i = 1; i <= count; ++i) EXPECT_FLOAT_EQ(world.GetBullets()[i]->GetDT(), GlobalTimer::dT);
            // Queued expiration kills; the following world update unregisters and removes.
            for (const auto& bullet : world.GetBullets())
                Events::GetBus().Post(BulletTimeoutEvent(bullet.get(), 100));
            Events::ProcessQueuedEvents();
            world.Update();
            EXPECT_TRUE(world.GetBullets().empty());
            Events::GetBus().Clear();
        }
    }
}

TEST_F(BulletSpecialTest, ActualHostileDamageExcludesOverkillDeadTargetsAndSpecialDescendants) {
    auto* player = task.GetPlayerManager()->GetPlayer(0);
    player->CreatePlayerTank(30, 2, 30);
    Tank enemy; enemy.identity = TankIdentity::Enemy(10); enemy.health = 25;
    Hit(Shot(TankType::TYPE_GREY, TankType::TYPE_GREY, false), &enemy);
    EXPECT_DOUBLE_EQ(player->GetSpecialStatus().progress, .25);
    Hit(Shot(TankType::TYPE_GREY, TankType::TYPE_GREY, false), &enemy);
    EXPECT_DOUBLE_EQ(player->GetSpecialStatus().progress, .25);
    enemy.health = 1000;
    auto* parent = Shot(TankType::TYPE_YELLOW, TankType::TYPE_RED, true);
    const auto start = world.GetBullets().size();
    parent->HandleLevelCollision(1, 0, parent->GetRY());
    ASSERT_GT(world.GetBullets().size(), start);
    for (size_t i = start; i < world.GetBullets().size(); ++i) {
        auto* child = world.GetBullets()[i].get();
        EXPECT_EQ(child->GetAttackOrigin(), Special::AttackOrigin::Special);
        Hit(child, &enemy);
    }
    EXPECT_DOUBLE_EQ(player->GetSpecialStatus().progress, .25);
}

TEST_F(BulletSpecialTest, RecreatedPlayerSlotCannotReceiveOldProjectileRewards) {
    auto* manager = task.GetPlayerManager();
    manager->GetPlayer(1)->CreatePlayerTank(30, 2, 30);
    auto* old = Shot(TankType::TYPE_GREY, TankType::TYPE_GREY, false, 1);
    manager->SetNumPlayers(1); manager->SetNumPlayers(2);
    auto* replacement = manager->GetPlayer(1);
    replacement->CreatePlayerTank(30, 2, 30);
    Tank enemy; enemy.identity = TankIdentity::Enemy(10); enemy.health = 100;
    Hit(old, &enemy);
    EXPECT_DOUBLE_EQ(replacement->GetSpecialStatus().progress, 0);
    enemy.health = 50;
    Hit(Shot(TankType::TYPE_GREY, TankType::TYPE_GREY, false, 1), &enemy);
    EXPECT_DOUBLE_EQ(replacement->GetSpecialStatus().progress, .5);
}

TEST_F(BulletSpecialTest, FriendlyAndSelfEffectsDoNotChargeAndDeadAttackersEarnNothing) {
    auto* manager = task.GetPlayerManager();
    auto* shooter = manager->GetPlayer(0);
    auto* own = shooter->CreatePlayerTank(30, 2, 30);
    auto* ally = manager->GetPlayer(1)->CreatePlayerTank(40, 2, 40);
    ally->health = 10;
    Hit(Shot(TankType::TYPE_GREY, TankType::TYPE_GREY, false), ally);
    Hit(Shot(TankType::TYPE_GREY, TankType::TYPE_GREY, false), own);
    EXPECT_DOUBLE_EQ(shooter->GetSpecialStatus().progress, 0);
    EXPECT_DOUBLE_EQ(manager->GetPlayer(1)->GetSpecialStatus().progress, 0);
    own->health = 0;
    Tank enemy; enemy.identity = TankIdentity::Enemy(10); enemy.health = 50;
    Hit(Shot(TankType::TYPE_GREY, TankType::TYPE_GREY, false), &enemy);
    EXPECT_DOUBLE_EQ(shooter->GetSpecialStatus().progress, 0);
}

TEST_F(BulletSpecialTest, ActivationRejectsUnsupportedDeadAndRecoveringContextsWithoutSpending) {
    auto* player = task.GetPlayerManager()->GetPlayer(1);
    auto* tank = player->CreatePlayerTank(30, 2, 30);
    player->GetSpecialController().Grant(1);
    tank->SetType(TankType::TYPE_GREY, TankType::TYPE_GREY);
    tank->fireTimer = 10;
    tank->Special(1);
    EXPECT_TRUE(world.GetBullets().empty());
    EXPECT_EQ(player->GetSpecialStatus().state, Special::ActivationState::UnsupportedAttack);
    tank->SetType(TankType::TYPE_BLUE, TankType::TYPE_GREY);
    tank->fireTimer = 0;
    tank->Special(1);
    EXPECT_EQ(player->GetSpecialStatus().state, Special::ActivationState::WeaponRecovering);
    EXPECT_TRUE(world.GetBullets().empty());
    tank->fireTimer = 10; tank->alive = false;
    tank->Special(1);
    EXPECT_EQ(player->GetSpecialStatus().state, Special::ActivationState::NoControlledTank);
    EXPECT_DOUBLE_EQ(player->GetSpecialStatus().progress, 1);
    tank->alive = true;
    tank->Special(std::numeric_limits<float>::quiet_NaN());
    EXPECT_TRUE(world.GetBullets().empty());
    EXPECT_DOUBLE_EQ(player->GetSpecialStatus().progress, 1);
    tank->Special(1); // Player two can fire without a living player-one tank.
    EXPECT_EQ(world.GetBullets().size(), 2u);
    EXPECT_DOUBLE_EQ(player->GetSpecialStatus().progress, 0);
}

TEST_F(BulletSpecialTest, PlayerMetricsRecordTimeToUseAndTypedRejections) {
    auto* player = task.GetPlayerManager()->GetPlayer(0);
    auto* tank = player->CreatePlayerTank(30, 2, 30);
    tank->fireTimer = 10;
    tank->Special(1);
    EXPECT_EQ(player->GetSpecialMetrics().rejections[static_cast<size_t>(Special::ActivationState::Charging)], 1u);
    player->GetSpecialController().Grant(1);
    player->UpdateSpecial(2);
    tank->Special(1);
    EXPECT_EQ(player->GetSpecialMetrics().activations, 1u);
    EXPECT_DOUBLE_EQ(player->GetSpecialMetrics().firstActivationSeconds, 2);
    EXPECT_DOUBLE_EQ(player->GetSpecialMetrics().readySeconds, 2);
    tank->Kill();
    EXPECT_DOUBLE_EQ(player->GetSpecialStatus().progress, 0);
}
