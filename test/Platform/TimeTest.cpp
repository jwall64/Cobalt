#include <gtest/gtest.h>

#include <Cobalt/Platform/Thread.hpp>
#include <Cobalt/Platform/Time.hpp>

TEST(TimeTest, GetCurrentTimeIsPlausibleAndMonotonic) {
    const co::u64 t1 = co::getCurrentTime();
    // Must be after 2020-01-01T00:00:00Z (in ms).
    EXPECT_GT(t1, 1577836800000ULL);

    ASSERT_EQ(co::sleep(20), co::Result::SUCCESS);
    const co::u64 t2 = co::getCurrentTime();
    EXPECT_GE(t2, t1);
}

TEST(TimeTest, UtcFromComponentsConvertsKnownDates) {
    co::u64 ts = 123;

    ASSERT_EQ(co::utcFromComponents(1970, 1, 1, 0, 0, 0, &ts), co::Result::SUCCESS);
    EXPECT_EQ(ts, 0ULL);

    ASSERT_EQ(co::utcFromComponents(2000, 1, 1, 0, 0, 0, &ts), co::Result::SUCCESS);
    EXPECT_EQ(ts, 946684800000ULL);

    // Leap day 2024-02-29T12:34:56Z.
    ASSERT_EQ(co::utcFromComponents(2024, 2, 29, 12, 34, 56, &ts), co::Result::SUCCESS);
    EXPECT_EQ(ts, 1709210096000ULL);
}

TEST(TimeTest, UtcFromComponentsRejectsInvalidArguments) {
    co::u64 ts = 0;

    EXPECT_EQ(co::utcFromComponents(2024, 1, 1, 0, 0, 0, nullptr), co::Result::INVALID_ARGUMENT);
    EXPECT_EQ(co::utcFromComponents(1969, 12, 31, 23, 59, 59, &ts), co::Result::INVALID_ARGUMENT);
    EXPECT_EQ(co::utcFromComponents(10000, 1, 1, 0, 0, 0, &ts), co::Result::INVALID_ARGUMENT);
    EXPECT_EQ(co::utcFromComponents(2024, 0, 1, 0, 0, 0, &ts), co::Result::INVALID_ARGUMENT);
    EXPECT_EQ(co::utcFromComponents(2024, 13, 1, 0, 0, 0, &ts), co::Result::INVALID_ARGUMENT);
    EXPECT_EQ(co::utcFromComponents(2024, 1, 0, 0, 0, 0, &ts), co::Result::INVALID_ARGUMENT);
    EXPECT_EQ(co::utcFromComponents(2024, 1, 32, 0, 0, 0, &ts), co::Result::INVALID_ARGUMENT);
    EXPECT_EQ(co::utcFromComponents(2024, 1, 1, 24, 0, 0, &ts), co::Result::INVALID_ARGUMENT);
    EXPECT_EQ(co::utcFromComponents(2024, 1, 1, 0, 60, 0, &ts), co::Result::INVALID_ARGUMENT);
    EXPECT_EQ(co::utcFromComponents(2024, 1, 1, 0, 0, 60, &ts), co::Result::INVALID_ARGUMENT);
}
