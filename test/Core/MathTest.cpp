#include <gtest/gtest.h>

#include <Cobalt/Core/Math.hpp>
#include <Cobalt/Core/Types.hpp>

TEST(MathTest, MinAndMaxHandleEqualAndUnequalValues) {
    static_assert(co::min(1, 2) == 1);
    static_assert(co::max(1, 2) == 2);

    EXPECT_EQ(co::min(5, 3), 3);
    EXPECT_EQ(co::min(3, 5), 3);
    EXPECT_EQ(co::max(5, 3), 5);
    EXPECT_EQ(co::max(3, 5), 5);
    EXPECT_EQ(co::min(1.5, 2.5), 1.5);
    EXPECT_EQ(co::max(1.5, 2.5), 2.5);
}

TEST(MathTest, MinAndMaxCastTheirSecondArgument) {
    static_assert(co::min<co::i64>(1, 2.5) == 1);
    static_assert(co::max<co::i64>(1, 2.5) == 2);
    SUCCEED();
}

TEST(MathTest, ClampBoundsValues) {
    static_assert(co::clamp(5, 0, 3) == 3);
    static_assert(co::clamp(-1, 0, 3) == 0);

    EXPECT_EQ(co::clamp(2, 0, 3), 2);
    EXPECT_EQ(co::clamp(5, 0, 3), 3);
    EXPECT_EQ(co::clamp(-1, 0, 3), 0);
    EXPECT_EQ(co::clamp(1.5, 0.0, 1.0), 1.0);
}

TEST(MathTest, AlignmentFunctionsRoundToMultiples) {
    static_assert(co::alignDown(17, 8) == 16);
    static_assert(co::alignUp(17, 8) == 24);

    EXPECT_EQ(co::alignDown(16, 8), 16);
    EXPECT_EQ(co::alignDown(0, 8), 0);
    EXPECT_EQ(co::alignDown(23, 8), 16);
    EXPECT_EQ(co::alignUp(16, 8), 16);
    EXPECT_EQ(co::alignUp(0, 8), 0);
    EXPECT_EQ(co::alignUp(17, 8), 24);
}

TEST(MathTest, GcdAndLcmComputeCommonDivisorsAndMultiples) {
    static_assert(co::gcd(12, 8) == 4);

    EXPECT_EQ(co::gcd(12, 8), 4);
    EXPECT_EQ(co::gcd(7, 3), 1);
    EXPECT_EQ(co::gcd(0, 5), 5);
    EXPECT_EQ(co::lcm(4, 6), 12);
    EXPECT_EQ(co::lcm(0, 5), 0);
    EXPECT_EQ(co::lcm(5, 0), 0);
}

TEST(MathTest, FloorDivRoundsTowardsNegativeInfinity) {
    EXPECT_EQ(co::floorDiv(7, 3), 2);
    EXPECT_EQ(co::floorDiv(-7, 3), -3);
    EXPECT_EQ(co::floorDiv(7, -3), -3);
    EXPECT_EQ(co::floorDiv(-7, -3), 2);
}

TEST(MathTest, FloorModReturnsNonNegativeRemainderForPositiveDivisor) {
    EXPECT_EQ(co::floorMod(7, 3), 1);
    EXPECT_EQ(co::floorMod(-7, 3), 2);
    EXPECT_EQ(co::floorMod(6, 3), 0);
}

TEST(MathTest, AbsRemovesTheSign) {
    EXPECT_EQ(co::abs(-7), 7);
    EXPECT_EQ(co::abs(7), 7);
    EXPECT_EQ(co::abs(-2.5), 2.5);
}

TEST(MathTest, CeilAndFloorConvertFloatingPointToIntegers) {
    EXPECT_EQ(co::ceil<co::i32>(2.01), 3);
    EXPECT_EQ(co::ceil<co::i32>(2.0), 2);
    EXPECT_EQ(co::ceil<co::i32>(-2.01), -2);

    EXPECT_EQ(co::floor<co::i32>(2.99), 2);
    EXPECT_EQ(co::floor<co::i32>(2.0), 2);
    EXPECT_EQ(co::floor<co::i32>(-2.01), -3);
}
