#ifdef _MSC_VER
#pragma warning(disable : 4996)
#endif

#include "VideoTask.h"
#include "GameSettings.h"
#include "TankHandler.h"
#include "App.h"
#include "rendering/GLFunctions.h"
#include "rendering/GraphicsCapabilities.h"

#include <SDL2/SDL.h>
#include <iostream>
#include <vector>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

int VideoTask::scrWidth = GameSettings::DefaultWidth;
int VideoTask::scrHeight = GameSettings::DefaultHeight;
int VideoTask::scrBPP = 32;
int VideoTask::difficultySetting = GameSettings::DefaultDifficulty;
GameSettings VideoTask::currentSettings;

VideoTask::VideoTask()
{
}

bool VideoTask::Start()
{
    GameSettings& settings = currentSettings;
    settings = GameSettings();

    if (-1 == SDL_InitSubSystem(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK))
    {
        Logger::Get().WriteError("VideoTask::Start Failed: %s\n", SDL_GetError());
        Logger::Get().WriteError("VideoTask::Start: SDL_InitSubSystem failed.\n");
        return false;
    }
    GraphicsPlatform platform = GraphicsPlatform::Linux;
#ifdef __EMSCRIPTEN__
    platform = GraphicsPlatform::Web;
#elif defined(__APPLE__)
    platform = GraphicsPlatform::MacOS;
#elif defined(_WIN32)
    platform = GraphicsPlatform::Windows;
#endif
    const ContextRequest context = ChooseContextRequest(platform);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, context.major);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, context.minor);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,
        context.profile == GraphicsProfile::ES2 ? SDL_GL_CONTEXT_PROFILE_ES :
        context.profile == GraphicsProfile::Core32 ? SDL_GL_CONTEXT_PROFILE_CORE :
        SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);

    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 16);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 1);
    SDL_GL_SetAttribute(SDL_GL_BUFFER_SIZE, 1);

    std::vector<std::string> settingsDiagnostics;
    if (!GameSettings::LoadFromFile("settings.txt", settings, settingsDiagnostics))
    {
        Logger::Get().WriteError("VideoTask::Start: Failed to open settings.txt\n");
        Logger::Get().Write("VideoTask::Start: Using default settings\n");
    }
    else
    {
        for (const std::string& diagnostic : settingsDiagnostics)
            Logger::Get().WriteError("VideoTask::Start: %s\n", diagnostic.c_str());
    }

    char* preferenceDirectory = SDL_GetPrefPath("tankgame", "tankgame");
    if (preferenceDirectory)
    {
        const std::string userSettingsPath = std::string(preferenceDirectory) + "settings.txt";
        SDL_free(preferenceDirectory);
        if (GameSettings::LoadFromFile(userSettingsPath, settings, settingsDiagnostics))
            for (const std::string& diagnostic : settingsDiagnostics)
                Logger::Get().WriteError("VideoTask::Start: user %s\n", diagnostic.c_str());
    }
    else
    {
        Logger::Get().WriteError("VideoTask::Start: SDL_GetPrefPath failed: %s\n", SDL_GetError());
    }

    scrWidth = settings.width;
    scrHeight = settings.height;
    VideoTask::difficultySetting = settings.difficulty;
    flags = SDL_WINDOW_OPENGL | (settings.fullscreen ? SDL_WINDOW_FULLSCREEN : 0);
#ifndef __EMSCRIPTEN__
    App::GetSingleton().soundTask->disable = !settings.soundEnabled;
    SDL_ShowCursor(SDL_DISABLE);
    SDL_SetRelativeMouseMode(SDL_TRUE);
#endif

#ifdef __EMSCRIPTEN__
    // Browser fullscreen must be requested explicitly from a user gesture.
    flags &= ~SDL_WINDOW_FULLSCREEN_DESKTOP;
#endif
    flags |= SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI;
    window = SDL_CreateWindow("tankgame", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, scrWidth, scrHeight, flags);
    if (!window)
    {
        Logger::Get().WriteError("VideoTask::Start: SDL_CreateWindow failed: %s\n", SDL_GetError());
        return false;
    }

    glContext = SDL_GL_CreateContext(window);
    if (!glContext)
    {
        Logger::Get().WriteError("VideoTask::Start: WebGL/OpenGL context creation failed: %s\n", SDL_GetError());
        return false;
    }

    if (SDL_GL_MakeCurrent(window, glContext) != 0)
    {
        Logger::Get().WriteError("VideoTask::Start: context activation failed: %s\n", SDL_GetError());
        return false;
    }

    // Shared textures use loaded entry points (including mipmap generation)
    // in both renderers. Load them before GraphicsTask uploads any resources.
    std::string loaderError;
    if (!GLFunctions::Initialize(loaderError))
    {
        Logger::Get().WriteError("VideoTask::Start: %s\n", loaderError.c_str());
        SDL_GL_DeleteContext(glContext);
        glContext = nullptr;
        SDL_DestroyWindow(window);
        window = nullptr;
        return false;
    }

    SDL_GL_SetSwapInterval(1);
    RefreshDrawableSize();
    Logger::Get().Write("VideoTask::Start: graphics context ready at %dx%d.\n", scrWidth, scrHeight);

    return true;
}

bool VideoTask::ApplySettings(const GameSettings& requested, std::string& error)
{
    GameSettings settings = requested;
    settings.ValidateAndNormalize();
    if (window)
    {
        const Uint32 targetFullscreen = settings.fullscreen ? SDL_WINDOW_FULLSCREEN : 0;
        const Uint32 currentFullscreen = SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN;
        SDL_DisplayMode currentMode;
        SDL_zero(currentMode);
        SDL_GetWindowDisplayMode(window, &currentMode);
        const bool displayModeChanged = currentMode.w != settings.width || currentMode.h != settings.height;
        if (settings.fullscreen && displayModeChanged)
        {
            SDL_DisplayMode mode;
            SDL_zero(mode);
            mode.w = settings.width;
            mode.h = settings.height;
            if (SDL_SetWindowDisplayMode(window, &mode) != 0)
            {
                error = std::string("Unable to select display mode: ") + SDL_GetError();
                return false;
            }
        }
        if ((currentFullscreen != 0) != settings.fullscreen ||
            (settings.fullscreen && displayModeChanged))
        {
            if (SDL_SetWindowFullscreen(window, targetFullscreen) != 0)
            {
                error = std::string("Unable to change fullscreen mode: ") + SDL_GetError();
                return false;
            }
        }
        if (!settings.fullscreen)
            SDL_SetWindowSize(window, settings.width, settings.height);
    }

    currentSettings = settings;
    scrWidth = settings.width;
    scrHeight = settings.height;
    difficultySetting = settings.difficulty;
    if (App::GetSingleton().soundTask)
        App::GetSingleton().soundTask->disable = !settings.soundEnabled;
    error.clear();
    return true;
}

bool VideoTask::SaveUserSettings(const GameSettings& settings, std::string& error)
{
    char* preferenceDirectory = SDL_GetPrefPath("tankgame", "tankgame");
    if (!preferenceDirectory)
    {
        error = std::string("Unable to locate writable settings directory: ") + SDL_GetError();
        return false;
    }
    const std::string path = std::string(preferenceDirectory) + "settings.txt";
    SDL_free(preferenceDirectory);
    return settings.SaveToFile(path, error);
}

void VideoTask::Update()
{
    SDL_GL_SwapWindow(window);
}

bool VideoTask::RefreshDrawableSize()
{
#ifdef __EMSCRIPTEN__
    if (window)
    {
        const bool fullscreen = EM_ASM_INT({ return document.fullscreenElement === Module.canvas.parentElement; });
        int width, height;
        SDL_GetWindowSize(window, &width, &height);
        if (fullscreen)
        {
            if (!windowedWidth)
            {
                windowedWidth = width;
                windowedHeight = height;
            }
            const int targetWidth = EM_ASM_INT({ return Module.canvas.parentElement.clientWidth; });
            const int targetHeight = EM_ASM_INT({ return Module.canvas.parentElement.clientHeight; });
            if (targetWidth > 0 && targetHeight > 0 && (width != targetWidth || height != targetHeight))
                SDL_SetWindowSize(window, targetWidth, targetHeight);
            // SDL retains CSS dimensions when DPI returns to 1. Keep the
            // displayed surface equal to the logical window, not stale zoom.
            EM_ASM({
                Module.canvas.style.width = $0 + 'px';
                Module.canvas.style.height = $1 + 'px';
            }, targetWidth, targetHeight);
        }
        else
        {
            // Windowed play follows the available page area; use the same SDL
            // logical-size / drawable-size boundary as fullscreen and desktop.
            const int targetWidth = EM_ASM_INT({ return Math.max(1, Math.floor(window.innerWidth)); });
            const int targetHeight = EM_ASM_INT({ return Math.max(1, Math.floor(window.innerHeight - 112)); });
            if (width != targetWidth || height != targetHeight)
                SDL_SetWindowSize(window, targetWidth, targetHeight);
            EM_ASM({
                Module.canvas.style.width = $0 + 'px';
                Module.canvas.style.height = $1 + 'px';
            }, targetWidth, targetHeight);
            windowedWidth = windowedHeight = 0;
        }
    }
#endif
    scrWidth = 0;
    scrHeight = 0;
    if (window) SDL_GL_GetDrawableSize(window, &scrWidth, &scrHeight);
    return scrWidth > 0 && scrHeight > 0;
}

void VideoTask::Stop()
{
    GLFunctions::Shutdown();
    SDL_GL_DeleteContext(glContext);
    SDL_DestroyWindow(window);
    window = nullptr;
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
}
