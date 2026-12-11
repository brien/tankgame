#include "Logger.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>

Logger::Logger()
{
#ifdef TANKGAME_VERBOSE_LOGGING_DEFAULT
    verbose = true;
#endif
    const char *setting = std::getenv("TANKGAME_VERBOSE_LOGGING");
    if (setting) verbose = std::strcmp(setting, "1") == 0;
}

Logger &Logger::Get()
{
    static Logger log;
    return log;
}

bool Logger::Init()
{
    appLog.open("applog.txt");
    if (!appLog.is_open())
        WriteWarning("WARNING: Cannot open applog.txt; logging to console only.\n");
    return true;
}

void Logger::Write(const char *msg, ...)
{
    if (!verbose) return;
    va_list args;
    va_start(args, msg);
    WriteMessage(msg, args);
    va_end(args);
}

void Logger::WriteWarning(const char *msg, ...)
{
    va_list args;
    va_start(args, msg);
    WriteMessage(msg, args);
    va_end(args);
}

void Logger::WriteError(const char *msg, ...)
{
    va_list args;
    va_start(args, msg);
    WriteMessage(msg, args);
    va_end(args);
}

void Logger::WriteMessage(const char *msg, va_list args)
{
    // Key by format, so changing positions/IDs cannot defeat the rate limit.
    // Callers use fixed message templates; this logger runs on the game thread.
    const auto now = std::chrono::steady_clock::now();
    auto entry = repetitions.emplace(msg, Repetition{now, 0});
    auto &repeat = entry.first->second;
    if (!entry.second && now - repeat.lastWritten < std::chrono::seconds(1))
    {
        ++repeat.suppressed;
        return;
    }
    repeat.lastWritten = now;

    char buffer[1024];
    const int length = std::vsnprintf(buffer, sizeof(buffer), msg, args);
    if (length < 0) return;
    if (static_cast<std::size_t>(length) >= sizeof(buffer))
    {
        const char suffix[] = "... [truncated]\n";
        std::memcpy(buffer + sizeof(buffer) - sizeof(suffix), suffix, sizeof(suffix));
    }
    std::string output;
    if (repeat.suppressed)
        output = "[" + std::to_string(repeat.suppressed) + " similar messages suppressed] ";
    repeat.suppressed = 0;
    output += buffer;
    if (appLog.is_open()) appLog << output;
    std::cout << output;
    // Keep file output buffered, including Debug builds. Normal shutdown flushes it.
}
