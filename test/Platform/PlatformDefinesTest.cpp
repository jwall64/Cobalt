#include <gtest/gtest.h>

#include <Cobalt/Platform/PlatformDefines.hpp>

TEST(PlatformDefinesTest, ExactlyOnePrimaryPlatformIsDefined) {
    int count = 0;
#if defined(CO_PLATFORM_WINDOWS)
    ++count;
#endif
#if defined(CO_PLATFORM_LINUX)
    ++count;
#endif
#if defined(CO_PLATFORM_APPLE)
    ++count;
#endif
    EXPECT_EQ(count, 1);

#if defined(__linux__)
    EXPECT_TRUE(true);
#ifndef CO_PLATFORM_LINUX
    FAIL() << "Expected CO_PLATFORM_LINUX to be defined on Linux";
#endif
#endif
}

TEST(PlatformDefinesTest, ArchitectureMacroIsDefinedOnKnownTargets) {
#if defined(__x86_64__) || defined(__amd64__)
    #ifndef CO_ARCH_AMD64
    FAIL() << "Expected CO_ARCH_AMD64 to be defined";
    #endif
#elif defined(__i386__)
    #ifndef CO_ARCH_X86
    FAIL() << "Expected CO_ARCH_X86 to be defined";
    #endif
#elif defined(__aarch64__)
    #ifndef CO_ARCH_AARCH64
    FAIL() << "Expected CO_ARCH_AARCH64 to be defined";
    #endif
#endif
    SUCCEED();
}

TEST(PlatformDefinesTest, DebugBreakIsCallable) {
    // CO_DEBUG_BREAK may be either a macro or an inline function depending on compiler.
    auto trigger = []() { CO_DEBUG_BREAK(); };
    (void)trigger;
    SUCCEED();
}
