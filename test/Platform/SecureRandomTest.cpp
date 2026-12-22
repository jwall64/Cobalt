#include <gtest/gtest.h>

#include <Cobalt/Platform/SecureRandom.hpp>

#include <algorithm>
#include <cstring>
#include <filesystem>

namespace {

int countOpenFds() {
    int count = 0;
    for (const auto& entry : std::filesystem::directory_iterator("/proc/self/fd")) {
        (void)entry;
        ++count;
    }
    return count;
}

} // namespace

TEST(SecureRandomTest, RejectsEmptyBuffer) {
    co::u8 dummy = 0;
    EXPECT_EQ(co::secureRandom(co::Span<co::u8>(&dummy, 0)), co::Result::INVALID_ARGUMENT);
    EXPECT_EQ(co::secureRandom(co::Span<co::u8>()), co::Result::INVALID_ARGUMENT);
}

TEST(SecureRandomTest, FillsBufferWithNonTrivialData) {
    co::u8 a[64]{};
    co::u8 b[64]{};

    ASSERT_EQ(co::secureRandom(co::Span<co::u8>(a, sizeof(a))), co::Result::SUCCESS);
    ASSERT_EQ(co::secureRandom(co::Span<co::u8>(b, sizeof(b))), co::Result::SUCCESS);

    EXPECT_TRUE(std::any_of(std::begin(a), std::end(a), [](co::u8 v) { return v != 0; }));
    EXPECT_NE(std::memcmp(a, b, sizeof(a)), 0);
}

TEST(SecureRandomTest, FillsSingleByteAndLargeBuffers) {
    co::u8 one = 0;
    ASSERT_EQ(co::secureRandom(co::Span<co::u8>(&one, 1)), co::Result::SUCCESS);

    co::u8 large[16384]{};
    ASSERT_EQ(co::secureRandom(co::Span<co::u8>(large, sizeof(large))), co::Result::SUCCESS);
    EXPECT_TRUE(std::any_of(std::begin(large), std::end(large), [](co::u8 v) { return v != 0; }));
}

TEST(SecureRandomTest, DoesNotLeakFileDescriptors) {
#if defined(CO_PLATFORM_LINUX)
    const int before = countOpenFds();
    co::u8 buf[32]{};
    for (int i = 0; i < 16; ++i) {
        ASSERT_EQ(co::secureRandom(co::Span<co::u8>(buf, sizeof(buf))), co::Result::SUCCESS);
    }
    const int after = countOpenFds();
    EXPECT_EQ(after, before);
#else
    GTEST_SKIP() << "Open file descriptor counting uses Linux /proc/self/fd";
#endif
}
