#include <gtest/gtest.h>
#include <algorithm>
#include <vector>

#include "App.h"
#include "LevelHandler.h"
#include "TankHandler.h"
#include "events/Events.h"
#include "Bullet.h"
#include "GameTask.h"
#include "InputTask.h"
#include "GlobalTimer.h"
#include "rendering/HUDDataExtractor.h"
#include "rendering/SceneDataBuilder.h"

class GameTaskStateTest : public ::testing::Test {
protected:
    void SetUp() override {
        ASSERT_EQ(SDL_InitSubSystem(SDL_INIT_EVENTS | SDL_INIT_TIMER), 0);
        ASSERT_TRUE(input.Start());
        std::fill(InputTask::keys, InputTask::keys + InputTask::keyCount, 0);
        app.gameTask = &task;
        app.videoTask = nullptr;
        app.graphicsTask = &graphics;
        app.soundTask = &sound;
        sound.disable = true;
        LevelHandler::Create();
        TankHandler::Create();
        LevelHandler::GetSingleton().SetGameWorld(&task.gameWorld);
        TankHandler::GetSingleton().SetGameWorld(&task.gameWorld);
        task.gameWorld.Initialize();
        task.playerManager.Initialize(&task.gameWorld);
        savedDelta = GlobalTimer::dT;
        GlobalTimer::dT = 0.1f;
    }

    void TearDown() override {
        Events::Clear();
        task.playerManager.ReleaseTanks();
        task.playerManager.Shutdown();
        task.gameWorld.Clear();
        task.gameWorld.Shutdown();
        TankHandler::Destroy();
        LevelHandler::Destroy();
        GlobalTimer::dT = savedDelta;
        input.Stop();
        SDL_QuitSubSystem(SDL_INIT_EVENTS | SDL_INIT_TIMER);
    }

    FX* CreateMovingEffect() {
        FX* effect = task.gameWorld.CreateFX(FxType::TYPE_SMOKE,
            1, 2, 3, 4, 0, 0, 0, 0, 0, 1, 1, 1, 1);
        effect->maxTime = 100;
        return effect;
    }

    void Play() { task.TransitionToState(GameTask::GameState::PLAYING); }
    void ReturnToMenu() { task.TransitionToState(GameTask::GameState::MENU); }
    void GameOver() { task.TransitionToState(GameTask::GameState::GAME_OVER); }

    void ExpectMenu(bool visible) {
        const bool started = task.IsGameStarted();
        const auto ui = HUDDataExtractor::ExtractCompleteUIData(
            *task.GetPlayerManager(), started, task.IsPaused(), !started,
            task.GetMenuState(), task.IsDebugMode());
        EXPECT_EQ(ui.menu.isVisible, visible);
        EXPECT_EQ(ui.gameStarted, !visible);
    }

    void StartMode(int mode) {
        ReturnToMenu();
        task.menuState = mode;
        std::fill(InputTask::keys, InputTask::keys + InputTask::keyCount, 0);
        InputTask::keys[SDL_SCANCODE_RETURN] = 1;
        task.Update();
        InputTask::keys[SDL_SCANCODE_RETURN] = 0;
    }

    void SelectSettingsMenu() {
        InputTask::keys[SDL_SCANCODE_RIGHT] = 1; task.Update(); InputTask::keys[SDL_SCANCODE_RIGHT] = 0;
        InputTask::keys[SDL_SCANCODE_DOWN] = 1; task.Update(); InputTask::keys[SDL_SCANCODE_DOWN] = 0;
        InputTask::keys[SDL_SCANCODE_DOWN] = 1; task.Update(); InputTask::keys[SDL_SCANCODE_DOWN] = 0;
    }

    GameWorld& World() { return task.gameWorld; }
    void ExpectOwnedPlayers(int count) {
        auto* manager = task.GetPlayerManager();
        ASSERT_EQ(manager->GetNumPlayers(), count);
        int playerTanks = 0;
        for (const auto& tank : World().GetTanks()) if (tank->isPlayer) ++playerTanks;
        EXPECT_EQ(playerTanks, count);
        for (int p = 0; p < count; ++p) {
            auto* player = manager->GetPlayer(p);
            ASSERT_NE(player, nullptr);
            auto* tank = player->GetControlledTank();
            ASSERT_NE(tank, nullptr);
            EXPECT_TRUE(std::any_of(World().GetTanks().begin(), World().GetTanks().end(),
                [tank](const auto& owned) { return owned.get() == tank; }));
            EXPECT_TRUE(tank->alive);
            EXPECT_EQ(tank->identity, TankIdentity::Player(p));
        }
        if (count == 1) EXPECT_EQ(manager->GetPlayer(1), nullptr);
    }

    App app;
    GraphicsTask graphics;
    SoundTask sound;
    static Gameplay::GameplayDefinitions Definitions() {
        auto definitions = Gameplay::BuildBuiltInDefinitions();
        definitions.playerChargingPolicies[1] = "timed";
        return definitions;
    }
    GameTask task{Definitions()};
    InputTask input;
    float savedDelta = 0;
};

TEST_F(GameTaskStateTest, EnemyCounterTracksLivingEnemiesForBothPlayers) {
    StartMode(1);
    for (const auto& tank : World().GetTanks()) {
        if (tank->identity.IsEnemy()) tank->Kill();
    }
    SceneDataBuilder builder(TankHandler::GetSingleton(), LevelHandler::GetSingleton(),
        &World(), task.GetPlayerManager());
    const auto expectCount = [&](int expected) {
        const auto scene = builder.BuildSceneForPlayer(1);
        ASSERT_EQ(scene.uiData->playerHUDs.size(), 2u);
        for (const auto& hud : scene.uiData->playerHUDs)
            EXPECT_EQ(hud.enemiesRemaining, expected);
    };
    expectCount(0);
    Tank* enemy = World().CreateTank();
    enemy->identity = TankIdentity::Enemy(0);
    enemy->alive = true;
    enemy->x = 10000; // Off-screen enemies still count toward the level total.
    expectCount(1);
    enemy->Kill(); // Still owned by the world until cleanup.
    expectCount(0);
}

TEST_F(GameTaskStateTest, ReturningToMenuRestoresInitialTitleScene) {
    ASSERT_TRUE(task.Start());
    const auto initialCameras = graphics.sceneDataBuilder->ExtractCameraData();
    ASSERT_EQ(initialCameras.size(), 1u);
    EXPECT_FLOAT_EQ(initialCameras[0].position.x, 40.0f);
    EXPECT_FLOAT_EQ(initialCameras[0].position.y, 60.0f);
    EXPECT_FLOAT_EQ(initialCameras[0].position.z, 40.0f);
    EXPECT_FLOAT_EQ(initialCameras[0].focus.x, 30.0f);
    EXPECT_FLOAT_EQ(initialCameras[0].focus.y, 0.0f);
    EXPECT_FLOAT_EQ(initialCameras[0].focus.z, 40.0f);

    auto& level = LevelHandler::GetSingleton();
    std::vector<int> initialTerrain;
    for (int x = 0; x < 128; ++x)
        for (int z = 0; z < 128; ++z)
            initialTerrain.push_back(level.GetTerrainHeight(x, z));

    for (int mode = 0; mode < 3; ++mode) {
        for (bool fromGameOver : {false, true}) {
            StartMode(mode);
            for (auto& camera : graphics.cams) {
                camera.SetPos(10, 5, 20);
                camera.SetFocus(15, 0, 25);
            }
            if (fromGameOver) {
                GameOver();
                InputTask::keys[SDL_SCANCODE_RETURN] = 1;
            } else {
                InputTask::keys[SDL_SCANCODE_ESCAPE] = 1;
                task.Update();
                ASSERT_TRUE(task.IsPaused());
            }
            task.Update();
            std::fill(InputTask::keys, InputTask::keys + InputTask::keyCount, 0);
            ExpectMenu(true);

            const auto cameras = graphics.sceneDataBuilder->ExtractCameraData();
            ASSERT_EQ(cameras.size(), 1u);
            for (const auto& camera : graphics.cams) {
                EXPECT_FLOAT_EQ(camera.xpos(), initialCameras[0].position.x);
                EXPECT_FLOAT_EQ(camera.ypos(), initialCameras[0].position.y);
                EXPECT_FLOAT_EQ(camera.zpos(), initialCameras[0].position.z);
                EXPECT_FLOAT_EQ(camera.xfocus(), initialCameras[0].focus.x);
                EXPECT_FLOAT_EQ(camera.yfocus(), initialCameras[0].focus.y);
                EXPECT_FLOAT_EQ(camera.zfocus(), initialCameras[0].focus.z);
            }
            for (int x = 0; x < 128; ++x)
                for (int z = 0; z < 128; ++z)
                    ASSERT_EQ(level.GetTerrainHeight(x, z), initialTerrain[x * 128 + z]);
        }
    }
}

TEST_F(GameTaskStateTest, ReturningFromGameplayRestoresVisibleMenu) {
    ExpectMenu(true);
    Play();
    ExpectMenu(false);
    ReturnToMenu();
    ExpectMenu(true);
    Play();
    ExpectMenu(false);
    ReturnToMenu();
    ExpectMenu(true);
}

TEST_F(GameTaskStateTest, GameOverKeepsGameplayViewUntilReturningToMenu) {
    Play();
    GameOver();
    ExpectMenu(false);
    ReturnToMenu();
    ExpectMenu(true);
}

TEST_F(GameTaskStateTest, MenuFramesFreezeWorldWhileAllowingSelection) {
    FX* effect = CreateMovingEffect();
    // Verify this live entity would move and age if updated.
    effect->Update();
    ASSERT_GT(effect->x, 1.0f);
    const float x = effect->x;
    const float age = effect->time;

    InputTask::keys[SDL_SCANCODE_RIGHT] = 1;
    task.Update();
    EXPECT_EQ(task.GetMenuState(), 1);
    InputTask::keys[SDL_SCANCODE_RIGHT] = 0;
    for (int frame = 0; frame < 10; ++frame) task.Update();

    EXPECT_FLOAT_EQ(effect->x, x);
    EXPECT_FLOAT_EQ(effect->time, age);
    ExpectMenu(true);
}

TEST_F(GameTaskStateTest, SettingsCanBeOpenedAndChangedFromMainMenu) {
    SelectSettingsMenu();
    EXPECT_EQ(task.GetMenuState(), 3);
    InputTask::keys[SDL_SCANCODE_RETURN] = 1;
    task.Update();
    InputTask::keys[SDL_SCANCODE_RETURN] = 0;
    ASSERT_TRUE(task.IsSettingsOpen());

    InputTask::keys[SDL_SCANCODE_RIGHT] = 1;
    task.Update();
    InputTask::keys[SDL_SCANCODE_RIGHT] = 0;
    EXPECT_TRUE(task.GetSettings().fullscreen);
    const auto renderedSettings = HUDDataExtractor::ExtractSettingsMenuData(
        task.GetSettings(), task.GetSettingsSelection(), true);
    EXPECT_EQ(renderedSettings.type, MenuType::SETTINGS_MENU);
    EXPECT_EQ(renderedSettings.menuOptions[0], "Fullscreen: On");

    for (int row = 1; row <= 3; ++row)
    {
        InputTask::keys[SDL_SCANCODE_DOWN] = 1;
        task.Update();
        InputTask::keys[SDL_SCANCODE_DOWN] = 0;
        InputTask::keys[SDL_SCANCODE_RIGHT] = 1;
        task.Update();
        InputTask::keys[SDL_SCANCODE_RIGHT] = 0;
    }
    EXPECT_EQ(task.GetSettings().width, 1600);
    EXPECT_EQ(task.GetSettings().height, 900);
    EXPECT_EQ(task.GetSettings().difficulty, 1);
    EXPECT_FALSE(task.GetSettings().soundEnabled);
    EXPECT_EQ(task.GetPlayerManager()->GetDifficulty(), 1);
    EXPECT_TRUE(sound.disable);

    InputTask::keys[SDL_SCANCODE_ESCAPE] = 1;
    task.Update();
    InputTask::keys[SDL_SCANCODE_ESCAPE] = 0;
    EXPECT_FALSE(task.IsSettingsOpen());
    EXPECT_FALSE(task.IsGameStarted());
}

TEST_F(GameTaskStateTest, SettingsCanBeOpenedFromPausedGameAndReturnedToPause) {
    Play();
    InputTask::keys[SDL_SCANCODE_ESCAPE] = 1;
    task.Update();
    InputTask::keys[SDL_SCANCODE_ESCAPE] = 0;
    ASSERT_TRUE(task.IsPaused());

    InputTask::keys[SDL_SCANCODE_S] = 1;
    task.Update();
    InputTask::keys[SDL_SCANCODE_S] = 0;
    ASSERT_TRUE(task.IsSettingsOpen());
    EXPECT_TRUE(task.IsPaused());

    InputTask::keys[SDL_SCANCODE_ESCAPE] = 1;
    task.Update();
    InputTask::keys[SDL_SCANCODE_ESCAPE] = 0;
    EXPECT_FALSE(task.IsSettingsOpen());
    EXPECT_TRUE(task.IsPaused());
}

TEST_F(GameTaskStateTest, EscapeStopsSimulationOnTheTransitionFrame) {
    Play();
    FX* effect = CreateMovingEffect();
    InputTask::keys[SDL_SCANCODE_ESCAPE] = 1;
    task.Update();

    ExpectMenu(false);
    EXPECT_TRUE(task.IsPaused());
    EXPECT_FLOAT_EQ(effect->x, 1.0f);
    EXPECT_FLOAT_EQ(effect->time, 0.0f);
}

TEST_F(GameTaskStateTest, PickupsAreProcessedOncePerPlayerPerFrame) {
    StartMode(0);
    auto* player = task.GetPlayerManager()->GetPlayer(0);
    auto* tank = player->GetControlledTank();
    ASSERT_NE(tank, nullptr);
    LevelHandler::GetSingleton().Flatten(3);
    tank->SetPosition(30, 3, 30);
    tank->vy = 0;
    GlobalTimer::dT = 0;
    World().CreateItem(30, 3.1f, 30, TankType::TYPE_BLUE);
    World().CreateItem(30, 3.1f, 30, TankType::TYPE_RED);
    task.Update();
    EXPECT_EQ(player->GetScore(), 100);
    task.Update();
    EXPECT_EQ(player->GetScore(), 200);
}

TEST_F(GameTaskStateTest, EnterResumesPausedSessionWithoutResettingIt) {
    for (int mode = 0; mode < 3; ++mode) {
        SCOPED_TRACE(mode);
        StartMode(mode);
        auto* player = task.GetPlayerManager()->GetPlayer(0);
        auto* tank = player->GetControlledTank();
        player->AddScore(100);
        FX* effect = CreateMovingEffect();

        InputTask::keys[SDL_SCANCODE_ESCAPE] = 1;
        task.Update();
        ASSERT_TRUE(task.IsPaused());
        InputTask::keys[SDL_SCANCODE_ESCAPE] = 0;
        task.Update();
        EXPECT_FLOAT_EQ(effect->time, 0);

        InputTask::keys[SDL_SCANCODE_RETURN] = 1;
        task.Update();
        InputTask::keys[SDL_SCANCODE_RETURN] = 0;
        EXPECT_FALSE(task.IsPaused());
        ExpectMenu(false);
        EXPECT_EQ(task.IsVersusMode(), mode == 2);
        EXPECT_EQ(task.GetPlayerManager()->GetPlayer(0), player);
        EXPECT_EQ(player->GetControlledTank(), tank);
        EXPECT_EQ(player->GetScore(), 100);

        task.Update();
        EXPECT_GT(effect->x, 1);
        EXPECT_GT(effect->time, 0);
    }
}

TEST_F(GameTaskStateTest, PauseFreezesModeUntilSecondEscapeEndsSession) {
    for (int mode = 0; mode < 3; ++mode) {
        StartMode(mode);
        auto* player = task.GetPlayerManager()->GetPlayer(0);
        player->AddScore(100);
        player->AddWin();
        player->GetSpecialController().Grant(.5);
        FX* effect = CreateMovingEffect();
        auto* bullet = World().CreateBullet(Bullet{});
        World().CreateItem(1, 2, 3, TankType::TYPE_RED);
        Events::Post(BulletTimeoutEvent(bullet, 100));
        auto& level = LevelHandler::GetSingleton();
        level.RequestNextLevel(true);
        InputTask::keys[SDL_SCANCODE_ESCAPE] = 1;
        task.Update();
        ASSERT_TRUE(task.IsPaused());
        ExpectMenu(false);

        // Holding Escape is still the first press, not a second transition.
        InputTask::oldKeys[SDL_SCANCODE_ESCAPE] = 1;
        for (int frame = 0; frame < 10; ++frame) task.Update();
        EXPECT_TRUE(task.IsPaused());
        EXPECT_FLOAT_EQ(effect->x, 1);
        EXPECT_FLOAT_EQ(effect->time, 0);
        EXPECT_EQ(level.levelNumber, 48);
        EXPECT_EQ(player->GetScore(), 100);
        EXPECT_EQ(task.IsVersusMode(), mode == 2);
        EXPECT_FALSE(World().GetBullets().empty());

        InputTask::keys[SDL_SCANCODE_ESCAPE] = 0;
        task.Update();
        InputTask::oldKeys[SDL_SCANCODE_ESCAPE] = 0;
        InputTask::keys[SDL_SCANCODE_ESCAPE] = 1;
        task.Update();
        InputTask::keys[SDL_SCANCODE_ESCAPE] = 0;
        ExpectMenu(true);
        EXPECT_FALSE(task.IsPaused());
        EXPECT_FALSE(task.IsVersusMode());
        // Neither queued events nor a deferred reload may resurrect the game.
        Events::ProcessQueuedEvents();
        level.ProcessPendingLevelChange();
        EXPECT_TRUE(World().GetTanks().empty());
        EXPECT_TRUE(World().GetBullets().empty());
        EXPECT_TRUE(World().GetItems().empty());
        EXPECT_TRUE(World().GetFX().empty());
        EXPECT_EQ(level.fileName, "levels/title@@.txt");
        player = task.GetPlayerManager()->GetPlayer(0);
        EXPECT_EQ(player->GetControlledTank(), nullptr);
        EXPECT_EQ(player->GetScore(), 0);
        EXPECT_EQ(player->GetWins(), 0);
        EXPECT_FLOAT_EQ(player->GetSpecialStatus().progress, 0);
        StartMode(mode);
        EXPECT_FALSE(task.IsPaused());
        ExpectOwnedPlayers(mode == 0 ? 1 : 2);
    }
}

TEST_F(GameTaskStateTest, EveryModeTransitionStartsFreshSession) {
    for (int from = 0; from < 3; ++from) {
        for (int to = 0; to < 3; ++to) {
            SCOPED_TRACE(from);
            SCOPED_TRACE(to);
            StartMode(from);
            auto* player = task.GetPlayerManager()->GetPlayer(0);
            player->AddScore(100);
            player->AddWin();
            player->GetSpecialController().Grant(.5);
            World().CreateBullet(Bullet{});
            CreateMovingEffect();
            StartMode(to);
            ExpectOwnedPlayers(to == 0 ? 1 : 2);
            EXPECT_EQ(task.IsVersusMode(), to == 2);
            EXPECT_EQ(task.GetPlayerManager()->IsVersusMode(), to == 2);
            EXPECT_TRUE(World().GetBullets().empty());
            EXPECT_TRUE(World().GetFX().empty());
            player = task.GetPlayerManager()->GetPlayer(0);
            EXPECT_EQ(player->GetScore(), 0);
            EXPECT_EQ(player->GetWins(), 0);
            EXPECT_FLOAT_EQ(player->GetSpecialStatus().progress, 0);
            EXPECT_EQ(World().GetTanks().size(), static_cast<size_t>(
                LevelHandler::GetSingleton().GetEnemyCountForLevel(48) + (to == 0 ? 1 : 2)));
        }
    }
}

TEST_F(GameTaskStateTest, CoopDeathReloadsBothPlayersAndDiscardsOldEvents) {
    StartMode(1);
    auto* manager = task.GetPlayerManager();
    for (int deadPlayer : {0, 1, 0, 1}) {
        auto* tank = manager->GetPlayer(deadPlayer)->GetControlledTank();
        tank->alive = false;
        tank->deadtime = 1;
        auto* bullet = World().CreateBullet(Bullet{});
        Events::Post(BulletTimeoutEvent(bullet, 100));
        manager->NextFrame();
        // Reload is deferred until the caller has finished using entity pointers.
        EXPECT_EQ(manager->GetPlayer(deadPlayer)->GetControlledTank(), tank);
        LevelHandler::GetSingleton().ProcessPendingLevelChange();
        Events::ProcessQueuedEvents();
        ExpectOwnedPlayers(2);
        EXPECT_TRUE(World().GetBullets().empty());
        EXPECT_EQ(LevelHandler::GetSingleton().levelNumber, 48);
    }
}

TEST_F(GameTaskStateTest, VersusAwardsOneWinPerRoundAndRestoresBothPlayers) {
    StartMode(2);
    auto* manager = task.GetPlayerManager();
    for (int round = 1; round <= 3; ++round) {
        manager->GetPlayer(1)->GetControlledTank()->alive = false;
        for (int frame = 0; frame < 10; ++frame) manager->NextFrame();
        EXPECT_EQ(manager->GetPlayer(0)->GetWins(), round);
        EXPECT_EQ(manager->GetPlayer(1)->GetWins(), 0);
        manager->GetPlayer(1)->GetControlledTank()->deadtime = 2;
        manager->NextFrame();
        LevelHandler::GetSingleton().ProcessPendingLevelChange();
        ExpectOwnedPlayers(2);
    }
    EXPECT_TRUE(manager->HasWinner());
    GameOver();
    StartMode(0);
    ExpectOwnedPlayers(1);
    EXPECT_FALSE(manager->HasWinner());
}

TEST_F(GameTaskStateTest, SimultaneousVersusDeathsDoNotAwardWin) {
    StartMode(2);
    auto* manager = task.GetPlayerManager();
    for (int p = 0; p < 2; ++p) {
        manager->GetPlayer(p)->GetControlledTank()->alive = false;
        manager->GetPlayer(p)->GetControlledTank()->deadtime = 2;
    }
    manager->NextFrame();
    LevelHandler::GetSingleton().ProcessPendingLevelChange();
    ExpectOwnedPlayers(2);
    EXPECT_EQ(manager->GetPlayer(0)->GetWins(), 0);
    EXPECT_EQ(manager->GetPlayer(1)->GetWins(), 0);
}

TEST_F(GameTaskStateTest, InputLevelAdvanceIsAppliedAfterBothPlayersUpdate) {
    StartMode(1);
    InputTask::keys[SDL_SCANCODE_T] = 1;
    task.Update();
    InputTask::keys[SDL_SCANCODE_T] = 0;
    ExpectOwnedPlayers(2);
    EXPECT_EQ(LevelHandler::GetSingleton().levelNumber, 49);
    task.Update();
    ExpectOwnedPlayers(2);
}

TEST_F(GameTaskStateTest, VersusUsesDistinctAuthoredSpawns) {
    StartMode(2);
    auto& level = LevelHandler::GetSingleton();
    auto* manager = task.GetPlayerManager();
    for (int p = 0; p < 2; ++p) {
        const auto* tank = manager->GetPlayer(p)->GetControlledTank();
        EXPECT_FLOAT_EQ(tank->x, level.enemy[8 + p][0]);
        EXPECT_FLOAT_EQ(tank->z, level.enemy[8 + p][1]);
        EXPECT_FLOAT_EQ(tank->y, Gameplay::BuiltInDefinitions().player.spawnHeight);
    }
    EXPECT_NE(manager->GetPlayer(0)->GetControlledTank()->x,
              manager->GetPlayer(1)->GetControlledTank()->x);
}

TEST_F(GameTaskStateTest, LevelChangesAndDeathsPreserveEachPlayersTypes) {
    for (int mode = 0; mode < 3; ++mode) {
        SCOPED_TRACE(mode);
        StartMode(mode);
        auto* manager = task.GetPlayerManager();
        const TankType primary[] = {TankType::TYPE_PURPLE, TankType::TYPE_YELLOW};
        const TankType secondary[] = {TankType::TYPE_YELLOW, TankType::TYPE_RED};
        for (int p = 0; p < manager->GetNumPlayers(); ++p) {
            auto* tank = manager->GetPlayer(p)->GetControlledTank();
            EXPECT_EQ(tank->GetPrimaryType(), TankType::TYPE_RED);
            EXPECT_EQ(tank->GetSecondaryType(), TankType::TYPE_BLUE);
            EXPECT_FLOAT_EQ(tank->y, Gameplay::BuiltInDefinitions().player.spawnHeight);
            tank->SetType(primary[p], secondary[p]);
        }
        for (bool advance : {true, false}) {
            if (advance) {
                LevelHandler::GetSingleton().RequestNextLevel(true);
            } else {
                auto* tank = manager->GetPlayer(0)->GetControlledTank();
                tank->alive = false;
                tank->deadtime = 2;
                manager->NextFrame();
            }
            LevelHandler::GetSingleton().ProcessPendingLevelChange();
            for (int p = 0; p < manager->GetNumPlayers(); ++p) {
                auto* tank = manager->GetPlayer(p)->GetControlledTank();
                ASSERT_NE(tank, nullptr);
                EXPECT_EQ(tank->GetPrimaryType(), primary[p]);
                EXPECT_EQ(tank->GetSecondaryType(), secondary[p]);
                const auto config = Gameplay::ResolveTankType(Gameplay::BuiltInDefinitions(), primary[p], secondary[p]);
                EXPECT_FLOAT_EQ(tank->GetStats().weapon.attack, config.attack);
                EXPECT_FLOAT_EQ(tank->GetStats().weapon.fireIntervalSeconds, config.fireIntervalSeconds);
                const auto resolved = Gameplay::ResolveTank(Gameplay::BuiltInDefinitions(),
                    primary[p], secondary[p], {false, manager->GetDifficulty(), 1});
                EXPECT_FLOAT_EQ(tank->GetStats().tank.maxHealth, resolved.tank.maxHealth);
                EXPECT_FLOAT_EQ(tank->GetStats().weapon.maxEnergy, resolved.weapon.maxEnergy);
                EXPECT_FLOAT_EQ(tank->GetStats().weapon.energyRegen, resolved.weapon.energyRegen);
                EXPECT_FLOAT_EQ(tank->y, Gameplay::BuiltInDefinitions().player.spawnHeight);
                EXPECT_FALSE(tank->isGrounded);
                tank->Fall();
                EXPECT_LT(tank->y, Gameplay::BuiltInDefinitions().player.spawnHeight);
                EXPECT_LT(tank->vy, 0);
            }
        }
    }
}

TEST_F(GameTaskStateTest, DirectRespawnPreservesTypesBeforeAndAfterDestructionNotification) {
    StartMode(0);
    auto* player = task.GetPlayerManager()->GetPlayer(0);
    for (bool notify : {false, true}) {
        auto* tank = player->GetControlledTank();
        tank->SetType(TankType::TYPE_BLUE, TankType::TYPE_PURPLE);
        tank->alive = false;
        if (notify) player->OnTankDestroyed();
        player->Respawn();
        tank = player->GetControlledTank();
        ASSERT_NE(tank, nullptr);
        EXPECT_TRUE(tank->alive);
        EXPECT_EQ(tank->GetPrimaryType(), TankType::TYPE_BLUE);
        EXPECT_EQ(tank->GetSecondaryType(), TankType::TYPE_PURPLE);
        EXPECT_FLOAT_EQ(tank->y, Gameplay::BuiltInDefinitions().player.spawnHeight);
    }
}

TEST_F(GameTaskStateTest, SpecialProgressSurvivesTransportAndOnlyDeadCoopPlayerResets) {
    StartMode(1);
    auto* manager = task.GetPlayerManager();
    manager->GetPlayer(0)->GetSpecialController().Grant(.6);
    manager->GetPlayer(1)->GetSpecialController().Grant(.4);
    LevelHandler::GetSingleton().RequestNextLevel(true);
    LevelHandler::GetSingleton().ProcessPendingLevelChange();
    EXPECT_DOUBLE_EQ(manager->GetPlayer(0)->GetSpecialStatus().progress, .6);
    EXPECT_DOUBLE_EQ(manager->GetPlayer(1)->GetSpecialStatus().progress, .4);
    manager->GetPlayer(1)->GetControlledTank()->health = 0;
    LevelHandler::GetSingleton().RequestNextLevel(false);
    LevelHandler::GetSingleton().ProcessPendingLevelChange();
    EXPECT_DOUBLE_EQ(manager->GetPlayer(0)->GetSpecialStatus().progress, .6);
    EXPECT_DOUBLE_EQ(manager->GetPlayer(1)->GetSpecialStatus().progress, 0);
}

TEST_F(GameTaskStateTest, VersusDamageUsesActualHealthAndRoundResetClearsBothPlayers) {
    StartMode(2);
    auto* manager = task.GetPlayerManager();
    auto* target = manager->GetPlayer(1)->GetControlledTank();
    target->health = 25;
    auto* bullet = World().CreateBullet(TankIdentity::Player(0), 200,
        TankType::TYPE_GREY, TankType::TYPE_GREY, 0, 1, Color(1,1,1), Color(1,1,1),
        30,2,30,0,0,0,false);
    manager->GetPlayer(1)->GetSpecialController().Grant(.7);
    Events::GetBus().Publish(BulletCollisionEvent(bullet, target, 30,2,30));
    EXPECT_DOUBLE_EQ(manager->GetPlayer(0)->GetSpecialStatus().progress, .25);
    EXPECT_DOUBLE_EQ(manager->GetPlayer(1)->GetSpecialStatus().progress, 0);
    LevelHandler::GetSingleton().RequestNextLevel(true);
    LevelHandler::GetSingleton().ProcessPendingLevelChange();
    EXPECT_DOUBLE_EQ(manager->GetPlayer(0)->GetSpecialStatus().progress, 0);
    EXPECT_DOUBLE_EQ(manager->GetPlayer(1)->GetSpecialStatus().progress, 0);
}

TEST_F(GameTaskStateTest, QueuedOldSessionDamageCannotRewardNewPlayers) {
    StartMode(0);
    auto* target = World().CreateTank(); target->identity = TankIdentity::Enemy(17);
    auto* bullet = World().CreateBullet(TankIdentity::Player(0), 200,
        TankType::TYPE_GREY, TankType::TYPE_GREY, 0, 1, Color(1,1,1), Color(1,1,1),
        30,2,30,0,0,0,false);
    Events::GetBus().Post(BulletCollisionEvent(bullet, target, 30,2,30));
    ReturnToMenu(); StartMode(0);
    Events::ProcessQueuedEvents();
    EXPECT_DOUBLE_EQ(task.GetPlayerManager()->GetPlayer(0)->GetSpecialStatus().progress, 0);
}

TEST_F(GameTaskStateTest, TimedChargingFreezesInPauseMenuAndGameOver) {
    StartMode(1);
    auto* player = task.GetPlayerManager()->GetPlayer(1);
    task.Update();
    const auto progress = player->GetSpecialStatus().progress;
    EXPECT_GT(progress, 0);
    InputTask::keys[SDL_SCANCODE_ESCAPE] = 1; task.Update();
    InputTask::keys[SDL_SCANCODE_ESCAPE] = 0;
    task.Update(); task.Update();
    EXPECT_DOUBLE_EQ(player->GetSpecialStatus().progress, progress);
    GameOver(); task.Update(); task.Update();
    EXPECT_DOUBLE_EQ(player->GetSpecialStatus().progress, progress);
    ReturnToMenu(); task.Update();
    EXPECT_DOUBLE_EQ(task.GetPlayerManager()->GetPlayer(0)->GetSpecialStatus().progress, 0);
}
