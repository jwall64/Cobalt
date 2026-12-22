#include <gtest/gtest.h>

#include <Cobalt/Core/Assert.hpp>
#include <Cobalt/Core/Types.hpp>

TEST(AssertTest, SuccessfulAssertionEvaluatesExpressionOnce) {
    co::i32 evaluations = 0;

    CO_ASSERT(++evaluations == 1);

    EXPECT_EQ(evaluations, 1);
}

TEST(AssertTest, SuccessfulAssertionDoesNotChangeControlFlow) {
    bool reached = false;

    if (true) {
        CO_ASSERT(true);
        reached = true;
    }

    EXPECT_TRUE(reached);
}

#ifndef NDEBUG
TEST(AssertTest, FailedAssertionTrapsInDebugBuild) {
    // The fatal log goes to stdout, which gtest death tests do not capture;
    // an empty regex checks that the assertion terminates the process.
    EXPECT_DEATH(CO_ASSERT(false), "");
}
#else
TEST(AssertTest, FailedAssertionExitsWith255InReleaseBuild) {
    EXPECT_EXIT(CO_ASSERT(false), ::testing::ExitedWithCode(255), "");
}
#endif
