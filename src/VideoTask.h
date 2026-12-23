#pragma once

#include <SDL2/SDL.h>
#include "ITask.h"
#include "GameSettings.h"
#include <string>

class VideoTask : public ITask
{
public:
    static GameSettings currentSettings;
    VideoTask();
    ~VideoTask() = default;

    // Render dimensions in drawable pixels (settings supply the initial window size).
    static int scrWidth, scrHeight, scrBPP;
    static int difficultySetting; // 0=easy, 1=normal, 2=hard (read from settings file)

    bool Start();
    bool ApplySettings(const GameSettings& settings, std::string& error);
    static bool SaveUserSettings(const GameSettings& settings, std::string& error);
    void Update();
    void Stop();

    // Query immediately before rendering, including display/DPI and canvas changes.
    // False means the drawable has no area and this frame should not be rendered.
    bool RefreshDrawableSize();

protected:
#ifdef __EMSCRIPTEN__
    int windowedWidth = 0;
    int windowedHeight = 0;
#endif
    int flags;
    SDL_Window *window = nullptr;
    SDL_Renderer *sdlRenderer;
    SDL_GLContext glContext;
};
