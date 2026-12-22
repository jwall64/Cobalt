#include <gtest/gtest.h>

#include <Cobalt/Core/Result.hpp>

namespace {

co::Result checkFails() {
    CO_CHECK(co::Result::INVALID_ARGUMENT);
    return co::Result::SUCCESS;
}

co::Result checkPasses() {
    CO_CHECK(co::Result::SUCCESS);
    return co::Result::NO_CHANGE;
}

co::Result checkPassesPositiveCode() {
    CO_CHECK(co::Result::END_OF_STREAM);
    return co::Result::SUCCESS;
}

} // namespace

TEST(ResultTest, DefaultConstructionIsSuccess) {
    const co::Result result;

    EXPECT_EQ(result.value, 0);
    EXPECT_EQ(static_cast<co::i32>(result), 0);
    EXPECT_TRUE(result.success());
    EXPECT_FALSE(result.error());
}

TEST(ResultTest, ConstructionFromIntegerCodes) {
    const co::Result positive(3);
    const co::Result negative(-1);
    const co::Result zero(0);

    EXPECT_EQ(positive.value, 3);
    EXPECT_EQ(negative.value, -1);
    EXPECT_FALSE(positive.success());
    EXPECT_FALSE(positive.error());
    EXPECT_FALSE(negative.success());
    EXPECT_TRUE(negative.error());
    EXPECT_TRUE(zero.success());
    EXPECT_FALSE(zero.error());
}

TEST(ResultTest, NamedConstantsHaveDocumentedValues) {
    static_assert(co::Result::SUCCESS == 0);
    static_assert(co::Result::END_OF_STREAM == 1);
    static_assert(co::Result::INVALID_ARGUMENT == -1);
    static_assert(co::Result::UNEXPECTED_ERROR == -999);

    EXPECT_EQ(co::Result(co::Result::OUT_OF_BOUNDS).value, -3);
    EXPECT_TRUE(co::Result(co::Result::NOT_FOUND).error());
}

TEST(ResultTest, CheckReturnsEarlyOnError) {
    EXPECT_EQ(checkFails().value, co::Result::INVALID_ARGUMENT);
}

TEST(ResultTest, CheckContinuesOnSuccess) {
    EXPECT_EQ(checkPasses().value, co::Result::NO_CHANGE);
}

TEST(ResultTest, CheckDoesNotTreatPositiveCodesAsErrors) {
    EXPECT_EQ(checkPassesPositiveCode().value, co::Result::SUCCESS);
}
