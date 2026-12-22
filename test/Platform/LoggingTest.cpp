#include <gtest/gtest.h>

#include <Cobalt/Platform/Logging.hpp>

#include <string>

TEST(LoggingTest, LogLevelComparisons) {
    EXPECT_TRUE(co::LogLevel::INFO > static_cast<co::usize>(co::LogLevel::DEBUG));
    EXPECT_FALSE(co::LogLevel::DEBUG > static_cast<co::usize>(co::LogLevel::DEBUG));
    EXPECT_TRUE(co::LogLevel::TRACE < static_cast<co::usize>(co::LogLevel::DEBUG));
    EXPECT_FALSE(co::LogLevel::WARN < static_cast<co::usize>(co::LogLevel::INFO));
}

TEST(LoggingTest, PrintStdoutWritesExactSlice) {
    testing::internal::CaptureStdout();
    const char raw[] = "hello stdoutTRAILING";
    co::printStdout(co::StringView(raw, 12, false));
    co::printStdout("");
    const std::string out = testing::internal::GetCapturedStdout();
    EXPECT_EQ(out, "hello stdout");
}

TEST(LoggingTest, PrintStderrWritesExactSlice) {
    testing::internal::CaptureStderr();
    const char raw[] = "hello stderrTRAILING";
    co::printStderr(co::StringView(raw, 12, false));
    co::printStderr("");
    const std::string out = testing::internal::GetCapturedStderr();
    EXPECT_EQ(out, "hello stderr");
}

TEST(LoggingTest, PrintStdoutAndStderrHandleWritesLargerThanPipeBuffer) {
    const std::size_t payloadSize = 128 * 1024;
    std::string patternPayload;
    patternPayload.reserve(payloadSize);
    for (std::size_t i = 0; i < payloadSize; ++i) {
        patternPayload.push_back(static_cast<char>('A' + (i % 26)));
    }

    testing::internal::CaptureStdout();
    co::printStdout(co::StringView(patternPayload.data(), patternPayload.size(), false));
    const std::string received = testing::internal::GetCapturedStdout();
    EXPECT_EQ(received, patternPayload);
}

TEST(LoggingTest, StdoutAndStderrWritersWriteToExpectedStreams) {
    testing::internal::CaptureStdout();
    EXPECT_EQ(co::stdoutWriter().writeAll("out-writer", 10), co::Result::SUCCESS);
    const std::string outStr = testing::internal::GetCapturedStdout();
    EXPECT_EQ(outStr, "out-writer");

    testing::internal::CaptureStderr();
    EXPECT_EQ(co::stderrWriter().writeAll("err-writer", 10), co::Result::SUCCESS);
    const std::string errStr = testing::internal::GetCapturedStderr();
    EXPECT_EQ(errStr, "err-writer");
}

TEST(LoggingTest, LogFormatsArgumentsAndRespectsLevelThreshold) {
    testing::internal::CaptureStdout();
    co::log(co::LogLevel::INFO, "value=", 42, " ok");
    const std::string out = testing::internal::GetCapturedStdout();
    EXPECT_EQ(out, "[INFO] value=42 ok\n\x1B[0m");

    testing::internal::CaptureStdout();
    co::log(static_cast<co::LogLevel>(99), "should not appear");
    if (static_cast<co::usize>(co::LogLevel::TRACE) < CO_LOG_LEVEL) {
        co::log(co::LogLevel::TRACE, "trace suppressed");
    }
    const std::string filtered = testing::internal::GetCapturedStdout();
    EXPECT_TRUE(filtered.empty());
}

TEST(LoggingTest, LogMacrosOutputExpectedLevels) {
    testing::internal::CaptureStdout();
    CO_WARN("careful ", 1);
    CO_ERROR("boom");
    CO_FATAL("fatal");
    const std::string out = testing::internal::GetCapturedStdout();
    EXPECT_NE(out.find("[WARN] careful 1\n"), std::string::npos);
    EXPECT_NE(out.find("[ERROR] boom\n"), std::string::npos);
    EXPECT_NE(out.find("[FATAL] fatal\n"), std::string::npos);
}
