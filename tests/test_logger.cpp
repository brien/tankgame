#include <gtest/gtest.h>
#include "Logger.h"

#include <chrono>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <sstream>
#include <thread>

class LoggerTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        previousVerbose = Logger::Get().IsVerbose();
        previousOutput = std::cout.rdbuf(output.rdbuf());
        Logger::Get().SetVerbose(false);
    }
    void TearDown() override
    {
        std::cout.rdbuf(previousOutput);
        Logger::Get().SetVerbose(previousVerbose);
    }
    bool previousVerbose;
    std::streambuf *previousOutput;
    std::ostringstream output;
};

TEST_F(LoggerTest, QuietModeSkipsDiagnosticsAndTheirArguments)
{
    int evaluated = 0;
    TANKGAME_LOG_DEBUG("quiet diagnostic %d\n", ++evaluated);
    Logger::Get().Write("quiet informational message\n");
    EXPECT_EQ(0, evaluated);
    EXPECT_TRUE(output.str().empty());
    Logger::Get().WriteWarning("test warning remains visible\n");
    Logger::Get().WriteError("test error remains visible\n");
    EXPECT_NE(std::string::npos, output.str().find("warning remains visible"));
    EXPECT_NE(std::string::npos, output.str().find("error remains visible"));
}

TEST_F(LoggerTest, VerboseModeEnablesDiagnostics)
{
    Logger::Get().SetVerbose(true);
    TANKGAME_LOG_DEBUG("enabled diagnostic %d\n", 42);
    EXPECT_EQ("enabled diagnostic 42\n", output.str());
}

TEST_F(LoggerTest, RepeatedMessagesAreLimitedEvenWhenArgumentsChange)
{
    Logger::Get().WriteWarning("repeated warning %d\n", 1);
    for (int i = 2; i <= 101; ++i)
        Logger::Get().WriteWarning("repeated warning %d\n", i);
    EXPECT_EQ("repeated warning 1\n", output.str());
    Logger::Get().WriteError("independent error\n");
    EXPECT_NE(std::string::npos, output.str().find("independent error"));
    std::this_thread::sleep_for(std::chrono::milliseconds(1100));
    Logger::Get().WriteWarning("repeated warning %d\n", 102);
    EXPECT_NE(std::string::npos, output.str().find(
        "[100 similar messages suppressed] repeated warning 102\n"));
}

TEST_F(LoggerTest, LongMessagesAreSafelyTruncated)
{
    const std::string message(4096, 'x');
    Logger::Get().WriteError("long diagnostic: %s\n", message.c_str());
    EXPECT_EQ(1023u, output.str().size());
    EXPECT_NE(std::string::npos, output.str().find("... [truncated]\n"));
}

TEST(LoggerPolicy, ReadsEnvironmentOverride)
{
    const char *setting = std::getenv("TANKGAME_VERBOSE_LOGGING");
    bool expected = false;
#ifdef TANKGAME_VERBOSE_LOGGING_DEFAULT
    expected = true;
#endif
    if (setting) expected = std::strcmp(setting, "1") == 0;
    EXPECT_EQ(expected, Logger::Get().IsVerbose());
}
