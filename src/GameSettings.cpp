#include "GameSettings.h"

#include <fstream>
#include <sstream>

namespace
{
bool ParseInteger(const std::string& text, int& value)
{
    std::istringstream input(text);
    input >> value;
    return input && input.peek() == std::char_traits<char>::eof();
}

bool ParseBoolean(const std::string& text, bool& value)
{
    int number = 0;
    if (!ParseInteger(text, number) || (number != 0 && number != 1)) return false;
    value = number == 1;
    return true;
}

void ApplyValue(GameSettings& settings, const std::string& key,
                const std::string& value, std::vector<std::string>& diagnostics)
{
    int integer = 0;
    bool boolean = false;
    bool valid = true;
    if (key == "fullscreen")
    {
        valid = ParseBoolean(value, boolean);
        if (valid) settings.fullscreen = boolean;
    }
    else if (key == "width")
    {
        valid = ParseInteger(value, integer) && integer >= GameSettings::MinWidth && integer <= GameSettings::MaxWidth;
        if (valid) settings.width = integer;
    }
    else if (key == "height")
    {
        valid = ParseInteger(value, integer) && integer >= GameSettings::MinHeight && integer <= GameSettings::MaxHeight;
        if (valid) settings.height = integer;
    }
    else if (key == "difficulty")
    {
        valid = ParseInteger(value, integer) && integer >= 0 && integer <= 2;
        if (valid) settings.difficulty = integer;
    }
    else if (key == "sound_enabled")
    {
        valid = ParseBoolean(value, boolean);
        if (valid) settings.soundEnabled = boolean;
    }
    else if (key == "sound_disabled")
    {
        valid = ParseBoolean(value, boolean);
        if (valid) settings.soundEnabled = !boolean;
    }
    else
    {
        diagnostics.push_back("Unknown setting '" + key + "'");
        return;
    }
    if (!valid) diagnostics.push_back("Invalid value for setting '" + key + "': " + value);
}

std::string Trim(const std::string& value)
{
    const std::string whitespace = " \t\r\n";
    const std::size_t first = value.find_first_not_of(whitespace);
    if (first == std::string::npos) return std::string();
    const std::size_t last = value.find_last_not_of(whitespace);
    return value.substr(first, last - first + 1);
}

bool IsComment(const std::string& line)
{
    return !line.empty() && (line[0] == '#' || line.compare(0, 2, "//") == 0);
}
}

bool GameSettings::ValidateAndNormalize()
{
    bool changed = false;
    if (width < MinWidth || width > MaxWidth)
    {
        width = DefaultWidth;
        changed = true;
    }
    if (height < MinHeight || height > MaxHeight)
    {
        height = DefaultHeight;
        changed = true;
    }
    if (difficulty < 0 || difficulty > 2)
    {
        difficulty = DefaultDifficulty;
        changed = true;
    }
    return changed;
}

bool GameSettings::LoadFromFile(const std::string& path, GameSettings& settings,
                                std::vector<std::string>& diagnostics)
{
    diagnostics.clear();
    std::ifstream file(path.c_str());
    if (!file) return false;

    std::vector<std::string> lines;
    std::string line;
    while (std::getline(file, line)) lines.push_back(Trim(line));
    if (lines.empty())
    {
        diagnostics.push_back("Settings file is empty; using defaults");
        return true;
    }

    // The historical file stores five values after their comment lines.
    // Detect that format by its first meaningful line and retain its order.
    std::size_t firstMeaningful = 0;
    while (firstMeaningful < lines.size() && (lines[firstMeaningful].empty() || IsComment(lines[firstMeaningful])))
        ++firstMeaningful;
    if (firstMeaningful == lines.size() || lines[firstMeaningful].find('=') == std::string::npos)
    {
        const char* keys[] = {"fullscreen", "width", "height", "difficulty", "sound_disabled"};
        std::size_t valueIndex = 0;
        for (const std::string& current : lines)
        {
            if (current.empty() || IsComment(current)) continue;
            if (valueIndex < sizeof(keys) / sizeof(keys[0]))
                ApplyValue(settings, keys[valueIndex++], current, diagnostics);
        }
        if (valueIndex < sizeof(keys) / sizeof(keys[0]))
            diagnostics.push_back("Legacy settings file is missing one or more values");
        return true;
    }

    const char* knownKeys[] = {"fullscreen", "width", "height", "difficulty", "sound_enabled"};
    bool seen[5] = {false, false, false, false, false};
    for (const std::string& current : lines)
    {
        if (current.empty() || IsComment(current)) continue;
        const std::size_t separator = current.find('=');
        if (separator == std::string::npos)
        {
            diagnostics.push_back("Expected key=value setting: " + current);
            continue;
        }
        const std::string key = Trim(current.substr(0, separator));
        for (std::size_t i = 0; i < sizeof(knownKeys) / sizeof(knownKeys[0]); ++i)
            if (key == knownKeys[i]) seen[i] = true;
        ApplyValue(settings, key, Trim(current.substr(separator + 1)), diagnostics);
    }
    for (std::size_t i = 0; i < sizeof(knownKeys) / sizeof(knownKeys[0]); ++i)
        if (!seen[i]) diagnostics.push_back("Missing setting '" + std::string(knownKeys[i]) + "'; using default");
    return true;
}

bool GameSettings::SaveToFile(const std::string& path, std::string& error) const
{
    std::ofstream file(path.c_str(), std::ios::out | std::ios::trunc);
    if (!file)
    {
        error = "Unable to open settings file for writing: " + path;
        return false;
    }
    file << "# Tankgame user settings\n"
         << "fullscreen=" << (fullscreen ? 1 : 0) << '\n'
         << "width=" << width << '\n'
         << "height=" << height << '\n'
         << "difficulty=" << difficulty << '\n'
         << "sound_enabled=" << (soundEnabled ? 1 : 0) << '\n';
    if (!file)
    {
        error = "Failed while writing settings file: " + path;
        return false;
    }
    error.clear();
    return true;
}
