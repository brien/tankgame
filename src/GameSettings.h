#pragma once

#include <string>
#include <vector>

// Persistent game options. Loading and saving are handled by the settings
// store introduced in the next implementation phase.
struct GameSettings
{
    enum : int
    {
        DefaultWidth = 1280,
        DefaultHeight = 720,
        DefaultDifficulty = 0,
        MinWidth = 320,
        MaxWidth = 7680,
        MinHeight = 240,
        MaxHeight = 4320
    };

    bool fullscreen = false;
    int width = DefaultWidth;
    int height = DefaultHeight;
    int difficulty = DefaultDifficulty;
    bool soundEnabled = true;

    // Replace invalid values with defaults. Returns true if any field changed.
    bool ValidateAndNormalize();

    // Load named settings or the legacy comment/value format. Missing and
    // invalid individual values retain their defaults and add diagnostics.
    static bool LoadFromFile(const std::string& path, GameSettings& settings,
                             std::vector<std::string>& diagnostics);
    bool SaveToFile(const std::string& path, std::string& error) const;
};
