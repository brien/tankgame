#include <iostream>
#include "App.h"
#include "GlobalTimer.h"
#include "GameTask.h"
#include "VideoTask.h"
#include <string>
#include "InputTask.h"
#include "LevelHandler.h"
#include "TankHandler.h"
#include "GameWorld.h"
#include "PlayerManager.h"
#include "Logger.h"
#include "events/Events.h"

void GameTask::SetUpGame()
{
    Logger::Get().Write("GameTask: Setting up new game...\n");
    
    // Clear any pending events from previous level/game
    Events::Clear();
    Logger::Get().Write("GameTask: Cleared event queue\n");
    
    playerManager.ReleaseTanks();
    gameWorld.Clear();
    versus = (menuState == 2);
    playerManager.ResetSession(menuState == 0 ? 1 : 2, versus);
    gameOver = false;
    timer = 0;

    LevelHandler::GetSingleton().SetPlayerManager(&playerManager);
    LevelHandler::GetSingleton().Init();
    if (!LevelHandler::GetSingleton().Load("levels/level0@@.txt"))
    {
        Logger::Get().WriteError("LevelHandler failed to load level.\n");
    }
    TankHandler::GetSingleton().Init();
    
    // Spawn player tanks through PlayerManager
    Logger::Get().Write("GameTask: Spawning player tanks via PlayerManager...\n");
    playerManager.SpawnPlayerTanks();
    Logger::Get().Write("GameTask: Player tanks spawned\n");
    
    Logger::Get().Write("GameTask: Game setup complete\n");
}

GameTask::GameTask() : GameTask(Gameplay::BuildBuiltInDefinitions()) {}

GameTask::GameTask(Gameplay::GameplayDefinitions definitions)
    : gameWorld(std::move(definitions))
{
    versus = false;
    gameOver = false;
    menuState = 0;
    timer = 0;
    debug = false;
    currentState = GameState::MENU;
    settingsOpen = false;
    settingsSelection = 0;
#ifndef __EMSCRIPTEN__
    SDL_SetRelativeMouseMode(SDL_TRUE);
#endif
}

GameTask::~GameTask()
{
}

void GameTask::SetUpMenu()
{
    auto& level = LevelHandler::GetSingleton();
    level.Init(); // Also cancels deferred level changes.
    if (!level.Load("levels/title@@.txt"))
    {
        Logger::Get().WriteError("LevelHandler failed to load title level.\n");
    }

    for (int i = 0; i < 4; i++)
    {
        App::GetSingleton().graphicsTask->cams[i].SetPos(40.0, 60.0, 40.0);
        App::GetSingleton().graphicsTask->cams[i].SetFocus(30.0, 0.0, 40.0);
    }
}

bool GameTask::Start()
{
    settings = VideoTask::currentSettings;
    playerManager.SetDifficulty(settings.difficulty);
    SetUpMenu();

    debug = false;
    
    // Initialize GameWorld with collision and combat systems
    gameWorld.Initialize();
    
    // Pass GameWorld to GraphicsTask and recreate SceneDataBuilder
    // (GraphicsTask starts before GameTask, so initial creation had nullptr gameWorld)
    App::GetSingleton().graphicsTask->SetGameWorld(&gameWorld);
    
    // Connect handlers to GameWorld (singletons are now initialized)
    TankHandler::GetSingleton().SetGameWorld(&gameWorld);
    LevelHandler::GetSingleton().SetGameWorld(&gameWorld);

    return true;
}

void GameTask::Stop()
{
    gameWorld.Shutdown();
}

void GameTask::Visible(bool visible)
{
}

void GameTask::OnResume()
{
    Logger::Get().Write("GameTask: OnResume - Initializing systems...\n");
    TankHandler::GetSingleton().Init();
    Logger::Get().Write("GameTask: Initializing PlayerManager...\n");
    playerManager.Initialize(&gameWorld);
    
    Logger::Get().Write("GameTask: OnResume complete\n");
}

void GameTask::OnSuspend()
{
    Visible(false);
}

void GameTask::Update()
{
    HandleCommonState();
     
    switch (currentState)
    {
    case GameState::MENU:
        HandleMenuState();
        break;
    case GameState::PLAYING:
        HandlePlayingState();
        break;
    case GameState::PAUSED:
        HandlePausedState();
        break;
    case GameState::GAME_OVER:
        HandleGameOverState();
        break;
    }

    // Debug output (only occasionally to avoid spam)
    static int debugCounter = 0;
    
    if (++debugCounter % 60 == 0) { // Log every 60 frames (~1 second at 60fps)
        Logger::Get().Write("GameWorld entities - Tanks: %zu, Bullets: %zu, Items: %zu, Effects: %zu | FPS: %.1f\n", 
                           gameWorld.GetTanks().size(), gameWorld.GetBullets().size(), 
                           gameWorld.GetItems().size(), gameWorld.GetFX().size(), GlobalTimer::GetFPS());
    }
}

void GameTask::HandleCommonState()
{
    if (InputTask::KeyDown(SDL_SCANCODE_M))
    {
        App::GetSingleton().soundTask->PauseMusic();
    }
}

void GameTask::HandleMenuState()
{
    // Menu frames do not advance the simulation.

    if (settingsOpen)
    {
        HandleSettingsState();
        return;
    }

    if (InputTask::KeyDown(SDL_SCANCODE_RETURN) || InputTask::MouseDown(1))
    {
        if (menuState == 3)
        {
            settingsOpen = true;
            settingsSelection = 0;
            settingsStatus.clear();
            return;
        }
        // isInputJoy managed by PlayerManager
        playerManager.SetInputJoystick(false);
        SetUpGame();
        TransitionToState(GameState::PLAYING);
        return;
    }

    if (InputTask::KeyDown(SDL_SCANCODE_I))
    {
        debug = true;
        App::GetSingleton().soundTask->PlayChannel(1);
    }

    if (InputTask::KeyDown(SDL_SCANCODE_2))
    {
        menuState = 1;
    }

    if (menuState == 0)
    {
        if (InputTask::KeyDown(SDL_SCANCODE_RIGHT) || InputTask::KeyDown(SDL_SCANCODE_D) || InputTask::GetAxis(0, 0) > 5000)
        {
            menuState = 1;
        }
    }
    else if (menuState == 1)
    {
        if (InputTask::KeyDown(SDL_SCANCODE_LEFT) || InputTask::KeyDown(SDL_SCANCODE_A) || InputTask::GetAxis(0, 0) < -5000)
        {
            menuState = 0;
        }
        if (InputTask::KeyDown(SDL_SCANCODE_DOWN) || InputTask::KeyDown(SDL_SCANCODE_S) || InputTask::GetAxis(0, 1) > 5000)
        {
            menuState = 2;
        }
    }
    else if (menuState == 2)
    {
        if (InputTask::KeyDown(SDL_SCANCODE_LEFT) || InputTask::KeyDown(SDL_SCANCODE_A) || InputTask::GetAxis(0, 0) < -5000)
        {
            menuState = 0;
        }
        if (InputTask::KeyDown(SDL_SCANCODE_UP) || InputTask::KeyDown(SDL_SCANCODE_W) || InputTask::GetAxis(0, 1) < -5000)
        {
            menuState = 1;
        }
        if (InputTask::KeyDown(SDL_SCANCODE_DOWN) || InputTask::KeyDown(SDL_SCANCODE_S) || InputTask::GetAxis(0, 1) > 5000)
        {
            menuState = 3;
        }
    }
    else if (menuState == 3 &&
        (InputTask::KeyDown(SDL_SCANCODE_UP) || InputTask::KeyDown(SDL_SCANCODE_W) || InputTask::GetAxis(0, 1) < -5000))
    {
        menuState = 2;
    }

    if (InputTask::KeyDown(SDL_SCANCODE_ESCAPE))
    {
        TaskHandler::GetSingleton().KillAllTasks();
    }
}

void GameTask::HandlePlayingState()
{
    // Pause before processing events, movement, or combat this frame.
    if (InputTask::KeyDown(SDL_SCANCODE_ESCAPE))
    {
        TransitionToState(GameState::PAUSED);
        return;
    }

    if (debug)
    {
        if (InputTask::KeyDown(SDL_SCANCODE_H))
        {
            LevelHandler::GetSingleton().RequestNextLevel(true);
        }
        if (InputTask::KeyDown(SDL_SCANCODE_L))
        {
            LevelHandler::GetSingleton().RequestNextLevel(false);
        }
    }

    // Process events first (handles collision queries, notifications, etc.)
    Events::ProcessQueuedEvents();
    
    // New unified update replaces individual handler updates
    gameWorld.Update();
    
    // Player management through PlayerManager
    playerManager.NextFrame();
    
    // Pickups are handled once by Player::Update() during playerManager.NextFrame().
    LevelHandler::GetSingleton().UpdateItems();

    if (!gameOver) LevelHandler::GetSingleton().ProcessPendingLevelChange();

    if (gameOver)
    {
        TransitionToState(GameState::GAME_OVER);
    }
}

void GameTask::HandlePausedState()
{
    if (settingsOpen)
    {
        HandleSettingsState();
        return;
    }
    if (InputTask::KeyDown(SDL_SCANCODE_S))
    {
        settingsOpen = true;
        settingsSelection = 0;
        settingsStatus.clear();
        return;
    }
    if (InputTask::KeyDown(SDL_SCANCODE_ESCAPE))
    {
        TransitionToState(GameState::MENU);
    }
    else if (InputTask::KeyDown(SDL_SCANCODE_RETURN))
    {
        TransitionToState(GameState::PLAYING);
    }
}

void GameTask::HandleSettingsState()
{
    if (InputTask::KeyDown(SDL_SCANCODE_ESCAPE))
    {
        settingsOpen = false;
        return;
    }

    const GameSettings previous = settings;
    const int vertical = InputTask::GetAxis(0, 1);
    if (InputTask::KeyDown(SDL_SCANCODE_DOWN) || InputTask::KeyDown(SDL_SCANCODE_S) || vertical > 5000)
        settingsSelection = (settingsSelection + 1) % 5;
    if (InputTask::KeyDown(SDL_SCANCODE_UP) || InputTask::KeyDown(SDL_SCANCODE_W) || vertical < -5000)
        settingsSelection = (settingsSelection + 4) % 5;

    const bool left = InputTask::KeyDown(SDL_SCANCODE_LEFT) || InputTask::KeyDown(SDL_SCANCODE_A) || InputTask::GetAxis(0, 0) < -5000;
    const bool right = InputTask::KeyDown(SDL_SCANCODE_RIGHT) || InputTask::KeyDown(SDL_SCANCODE_D) || InputTask::GetAxis(0, 0) > 5000;
    const bool activate = InputTask::KeyDown(SDL_SCANCODE_RETURN) || InputTask::MouseDown(1);
    if (settingsSelection == 0 && (left || right || activate)) settings.fullscreen = !settings.fullscreen;
    else if (settingsSelection == 1 && (left || right || activate))
    {
        const int widths[] = {800, 1024, 1280, 1600, 1920};
        const int heights[] = {600, 768, 720, 900, 1080};
        int index = 2;
        for (int i = 0; i < 5; ++i)
            if (settings.width == widths[i] && settings.height == heights[i]) index = i;
        index = (index + (left ? 4 : 1)) % 5;
        settings.width = widths[index];
        settings.height = heights[index];
    }
    else if (settingsSelection == 2 && (left || right || activate))
        settings.difficulty = (settings.difficulty + (left ? 2 : 1)) % 3;
    else if (settingsSelection == 3 && (left || right || activate))
        settings.soundEnabled = !settings.soundEnabled;
    else if (settingsSelection == 4 && activate)
        settingsOpen = false;

    if (settings.fullscreen != previous.fullscreen || settings.width != previous.width ||
        settings.height != previous.height || settings.difficulty != previous.difficulty ||
        settings.soundEnabled != previous.soundEnabled)
        ApplyCurrentSettings(previous);
}

void GameTask::ApplyCurrentSettings(const GameSettings& previous)
{
    playerManager.SetDifficulty(settings.difficulty);
    std::string error;
    if (App::GetSingleton().videoTask)
    {
        if (!App::GetSingleton().videoTask->ApplySettings(settings, error))
        {
            settings = previous;
            settingsStatus = error;
            Logger::Get().WriteError("Game settings change failed: %s\n", error.c_str());
            return;
        }
        if (!VideoTask::SaveUserSettings(settings, error))
        {
            settingsStatus = "Applied; save failed";
            Logger::Get().WriteError("Game settings save failed: %s\n", error.c_str());
        }
        else
        {
            settingsStatus = "Saved";
        }
    }
    else
    {
        VideoTask::currentSettings = settings;
        VideoTask::difficultySetting = settings.difficulty;
        if (App::GetSingleton().soundTask)
            App::GetSingleton().soundTask->disable = !settings.soundEnabled;
        settingsStatus = "Applied";
    }
}

void GameTask::HandleGameOverState()
{
    if (InputTask::KeyDown(SDL_SCANCODE_RETURN))
    {
        TransitionToState(GameState::MENU);
    }
}

void GameTask::TransitionToState(GameState newState)
{
    if (newState == GameState::MENU && currentState != GameState::MENU)
    {
        // Drop events holding entity pointers before destroying the old world.
        Events::Clear();
        playerManager.ReleaseTanks();
        gameWorld.Clear();
        playerManager.ResetSession(1, false);
        versus = false;
        gameOver = false;
        timer = 0;

        SetUpMenu();
    }
    currentState = newState;
}
