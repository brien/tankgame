#pragma once

#include <chrono>
#include <cstdarg>
#include <fstream>
#include <string>
#include <unordered_map>

// Avoid evaluating diagnostic arguments when verbose logging is disabled.
#define TANKGAME_LOG_DEBUG(...) do { \
    if (Logger::Get().IsVerbose()) Logger::Get().Write(__VA_ARGS__); \
} while (false)

class Logger
{
public:
    static Logger &Get();
    bool Init();
    bool IsVerbose() const { return verbose; }
    void SetVerbose(bool enabled) { verbose = enabled; }

    // Informational diagnostics are opt-in. Warnings/errors are always enabled.
    void Write(const char *msg, ...);
    void WriteWarning(const char *msg, ...);
    void WriteError(const char *msg, ...);

private:
    Logger();
    void WriteMessage(const char *msg, va_list args);

    struct Repetition
    {
        std::chrono::steady_clock::time_point lastWritten;
        unsigned long long suppressed = 0;
    };
    bool verbose = false;
    std::ofstream appLog;
    std::unordered_map<std::string, Repetition> repetitions;
};
