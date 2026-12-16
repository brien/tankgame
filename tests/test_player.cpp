#include <gtest/gtest.h>
#include "../src/Player.h"
#include "../src/GameWorld.h"
#include "../src/Tank.h"

// Mock or minimal GameWorld for testing purposes
class MockGameWorld : public GameWorld {
public:
    MockGameWorld() : GameWorld() {}
    
    // We'll override Create methods to return test tanks if needed
    Tank* CreateTestTank() {
        Tank* tank = CreateTank();
        if (tank) {
            tank->Init();
        }
        return tank;
    }
};

// Test fixture for Player tests
class PlayerTest : public ::testing::Test {
protected:
    void SetUp() override {
        gameWorld = new MockGameWorld();
        gameWorld->Initialize();
    }

    void TearDown() override {
        delete gameWorld;
    }

    MockGameWorld* gameWorld;
};

// === CONSTRUCTION AND BASIC PROPERTIES ===

TEST_F(PlayerTest, Constructor_InitializesPlayerIndex) {
    Player player(0, gameWorld);
    EXPECT_EQ(player.GetPlayerIndex(), 0);
}

TEST_F(PlayerTest, Constructor_InitializesWithNullTank) {
    Player player(0, gameWorld);
    EXPECT_FALSE(player.HasTank());
    EXPECT_EQ(player.GetControlledTank(), nullptr);
}

TEST_F(PlayerTest, Constructor_InitializesScoreToZero) {
    Player player(0, gameWorld);
    EXPECT_EQ(player.GetScore(), 0);
}

TEST_F(PlayerTest, Constructor_InitializesWinsToZero) {
    Player player(0, gameWorld);
    EXPECT_EQ(player.GetWins(), 0);
}

// === SCORE MANAGEMENT ===

TEST_F(PlayerTest, AddScore_IncreasesScore) {
    Player player(0, gameWorld);
    player.AddScore(100);
    EXPECT_EQ(player.GetScore(), 100);
}

TEST_F(PlayerTest, AddScore_AccumulatesMultipleTimes) {
    Player player(0, gameWorld);
    player.AddScore(100);
    player.AddScore(50);
    player.AddScore(25);
    EXPECT_EQ(player.GetScore(), 175);
}

TEST_F(PlayerTest, ResetScore_SetsScoreToZero) {
    Player player(0, gameWorld);
    player.AddScore(500);
    player.ResetScore();
    EXPECT_EQ(player.GetScore(), 0);
}

// === WINS TRACKING ===

TEST_F(PlayerTest, AddWin_IncreasesWinCount) {
    Player player(0, gameWorld);
    player.AddWin();
    EXPECT_EQ(player.GetWins(), 1);
}

TEST_F(PlayerTest, AddWin_AccumulatesMultipleWins) {
    Player player(0, gameWorld);
    player.AddWin();
    player.AddWin();
    player.AddWin();
    EXPECT_EQ(player.GetWins(), 3);
}

TEST_F(PlayerTest, ResetWins_SetsWinsToZero) {
    Player player(0, gameWorld);
    player.AddWin();
    player.AddWin();
    player.ResetWins();
    EXPECT_EQ(player.GetWins(), 0);
}

// === TANK CONTROL ===

// NOTE: Tank creation tests are skipped because they require LevelHandler singleton
// which is not available in the test environment. These would need proper mocking.

TEST_F(PlayerTest, TakeControlOf_NullTank_DoesNotCrash) {
    Player player(0, gameWorld);
    
    // Should not crash when taking control of nullptr
    EXPECT_NO_THROW(player.TakeControlOf(nullptr));
    EXPECT_FALSE(player.HasTank());
}

TEST_F(PlayerTest, ReleaseTank_HandlesNullTank) {
    Player player(0, gameWorld);
    
    // Should not crash when releasing with no tank
    EXPECT_NO_THROW(player.ReleaseTank());
}

// === MULTIPLE PLAYERS ===

TEST_F(PlayerTest, MultiplePlayersHaveUniqueIndices) {
    Player player1(0, gameWorld);
    Player player2(1, gameWorld);
    
    EXPECT_EQ(player1.GetPlayerIndex(), 0);
    EXPECT_EQ(player2.GetPlayerIndex(), 1);
}

// === INTEGRATION TESTS ===

TEST_F(PlayerTest, TwoPlayersUseIndependentSessionPoliciesAndOnlyLivingTanksTick) {
    auto definitions = Gameplay::BuildBuiltInDefinitions();
    definitions.playerChargingPolicies[1] = "timed";
    GameWorld configured(definitions);
    Player damage(0, &configured), timed(1, &configured);
    Tank* first = configured.CreateTank(); Tank* second = configured.CreateTank();
    damage.TakeControlOf(first); timed.TakeControlOf(second);
    damage.UpdateSpecial(6); timed.UpdateSpecial(6);
    EXPECT_DOUBLE_EQ(damage.GetSpecialStatus().progress, 0);
    EXPECT_DOUBLE_EQ(timed.GetSpecialStatus().progress, .5);
    damage.GetSpecialController().OnCombatResult({0, 4, true, Special::AttackOrigin::Normal, 25, false});
    EXPECT_DOUBLE_EQ(damage.GetSpecialStatus().progress, .25);
    EXPECT_EQ(timed.GetSpecialStatus().policyId, "timed");
    // Weapon pickup and difficulty changes preserve policy and progress.
    second->SetType(TankType::TYPE_BLUE, TankType::TYPE_PURPLE);
    timed.ApplyDifficultySettings(0);
    EXPECT_DOUBLE_EQ(timed.GetSpecialStatus().progress, .5);
    second->health = 0; timed.UpdateSpecial(6);
    EXPECT_DOUBLE_EQ(timed.GetSpecialStatus().progress, 0);
    damage.ReleaseTank(); timed.ReleaseTank();
}

TEST_F(PlayerTest, DestroyingPlayerDetachesTankPresentationAndActivationOwner) {
    auto* tank = gameWorld->CreateTank();
    {
        Player player(0, gameWorld);
        player.TakeControlOf(tank);
        EXPECT_EQ(tank->GetSpecialOwner(), &player);
    }
    EXPECT_EQ(tank->GetSpecialOwner(), nullptr);
    EXPECT_FALSE(tank->isPlayer);
}
