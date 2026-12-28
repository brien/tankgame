#include <gtest/gtest.h>
#include <SDL2/SDL.h>

#include "GameSettings.h"

#include <cstdio>
#include <fstream>
#include <sstream>
#include <vector>

namespace
{
class SettingsFile
{
public:
    explicit SettingsFile(const std::string& contents)
    {
        std::ostringstream name;
        char* preferenceDirectory = SDL_GetPrefPath("tankgame", "settings-tests");
        if (preferenceDirectory)
        {
            name << preferenceDirectory;
            SDL_free(preferenceDirectory);
        }
        else
        {
            name << "." << SDL_GetPlatform() << "-";
        }
        name << "tankgame-settings-" << this << ".txt";
        path = name.str();
        std::ofstream file(path.c_str());
        file << contents;
    }
    ~SettingsFile() { std::remove(path.c_str()); }
    std::string path;
};
}

TEST(GameSettingsTest, UsesCurrentStartupDefaults)
{
    const GameSettings settings;
    EXPECT_FALSE(settings.fullscreen);
    EXPECT_EQ(settings.width, 1280);
    EXPECT_EQ(settings.height, 720);
    EXPECT_EQ(settings.difficulty, 0);
    EXPECT_TRUE(settings.soundEnabled);
}

TEST(GameSettingsTest, KeepsValidValues)
{
    GameSettings settings;
    settings.fullscreen = true;
    settings.width = 1920;
    settings.height = 1080;
    settings.difficulty = 2;
    settings.soundEnabled = false;

    EXPECT_FALSE(settings.ValidateAndNormalize());
    EXPECT_TRUE(settings.fullscreen);
    EXPECT_EQ(settings.width, 1920);
    EXPECT_EQ(settings.height, 1080);
    EXPECT_EQ(settings.difficulty, 2);
    EXPECT_FALSE(settings.soundEnabled);
}

TEST(GameSettingsTest, ReplacesUnsupportedDimensionsWithDefaults)
{
    GameSettings settings;
    settings.width = 1;
    settings.height = 99999;

    EXPECT_TRUE(settings.ValidateAndNormalize());
    EXPECT_EQ(settings.width, GameSettings::DefaultWidth);
    EXPECT_EQ(settings.height, GameSettings::DefaultHeight);
}

TEST(GameSettingsTest, ReplacesOutOfRangeDifficultyWithDefault)
{
    GameSettings settings;
    settings.difficulty = 3;

    EXPECT_TRUE(settings.ValidateAndNormalize());
    EXPECT_EQ(settings.difficulty, GameSettings::DefaultDifficulty);
}

TEST(GameSettingsTest, LoadsNamedValues)
{
    const SettingsFile file("fullscreen=1\nwidth=1920\nheight=1080\ndifficulty=2\nsound_enabled=0\n");
    GameSettings settings;
    std::vector<std::string> diagnostics;
    ASSERT_TRUE(GameSettings::LoadFromFile(file.path, settings, diagnostics));
    EXPECT_TRUE(settings.fullscreen);
    EXPECT_EQ(settings.width, 1920);
    EXPECT_EQ(settings.height, 1080);
    EXPECT_EQ(settings.difficulty, 2);
    EXPECT_FALSE(settings.soundEnabled);
    EXPECT_TRUE(diagnostics.empty());
}

TEST(GameSettingsTest, RejectsLegacyPositionalFormatAndKeepsDefaults)
{
    const SettingsFile file("//Fullscreen\n1\n//Width\n1600\n//Height\n900\n"
                            "//Difficulty\n1\n//Disable Sound?\n1\n");
    GameSettings settings;
    std::vector<std::string> diagnostics;
    ASSERT_TRUE(GameSettings::LoadFromFile(file.path, settings, diagnostics));
    EXPECT_FALSE(settings.fullscreen);
    EXPECT_EQ(settings.width, GameSettings::DefaultWidth);
    EXPECT_EQ(settings.height, GameSettings::DefaultHeight);
    EXPECT_EQ(settings.difficulty, GameSettings::DefaultDifficulty);
    EXPECT_TRUE(settings.soundEnabled);
    EXPECT_GE(diagnostics.size(), 5u);
}

TEST(GameSettingsTest, KeepsDefaultsForMissingOrInvalidValuesIndependently)
{
    const SettingsFile file("width=oops\nheight=900\ndifficulty=8\nsound_enabled=2\n");
    GameSettings settings;
    std::vector<std::string> diagnostics;
    ASSERT_TRUE(GameSettings::LoadFromFile(file.path, settings, diagnostics));
    EXPECT_EQ(settings.width, GameSettings::DefaultWidth);
    EXPECT_EQ(settings.height, 900);
    EXPECT_EQ(settings.difficulty, GameSettings::DefaultDifficulty);
    EXPECT_TRUE(settings.soundEnabled);
    EXPECT_EQ(diagnostics.size(), 4u); // Three invalid values and missing fullscreen.
}

TEST(GameSettingsTest, ReportsUnknownKeysAndMalformedLines)
{
    const SettingsFile file("width=800\nfuture_option=1\nbroken\n");
    GameSettings settings;
    std::vector<std::string> diagnostics;
    ASSERT_TRUE(GameSettings::LoadFromFile(file.path, settings, diagnostics));
    EXPECT_EQ(settings.width, 800);
    ASSERT_GE(diagnostics.size(), 2u);
    EXPECT_NE(diagnostics[0].find("Unknown setting"), std::string::npos);
    EXPECT_NE(diagnostics[1].find("Expected named setting"), std::string::npos);
}

TEST(GameSettingsTest, ReportsMissingFile)
{
    GameSettings settings;
    std::vector<std::string> diagnostics;
    EXPECT_FALSE(GameSettings::LoadFromFile("/tmp/tankgame-settings-no-such-file", settings, diagnostics));
    EXPECT_EQ(settings.width, GameSettings::DefaultWidth);
}

TEST(GameSettingsTest, UserFileOverridesOnlyValuesItContains)
{
    const SettingsFile file("width=1920\nsound_enabled=0\n");
    GameSettings settings;
    settings.height = 900;
    std::vector<std::string> diagnostics;
    ASSERT_TRUE(GameSettings::LoadFromFile(file.path, settings, diagnostics));
    EXPECT_EQ(settings.width, 1920);
    EXPECT_EQ(settings.height, 900);
    EXPECT_FALSE(settings.soundEnabled);
}

TEST(GameSettingsTest, SavesAndReloadsSettings)
{
    const SettingsFile file("");
    GameSettings settings;
    settings.fullscreen = true;
    settings.width = 1600;
    settings.height = 900;
    settings.difficulty = 2;
    settings.soundEnabled = false;
    std::string error;
    ASSERT_TRUE(settings.SaveToFile(file.path, error)) << error;

    GameSettings loaded;
    std::vector<std::string> diagnostics;
    ASSERT_TRUE(GameSettings::LoadFromFile(file.path, loaded, diagnostics));
    EXPECT_TRUE(loaded.fullscreen);
    EXPECT_EQ(loaded.width, 1600);
    EXPECT_EQ(loaded.height, 900);
    EXPECT_EQ(loaded.difficulty, 2);
    EXPECT_FALSE(loaded.soundEnabled);
}
