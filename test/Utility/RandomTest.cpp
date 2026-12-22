#include <gtest/gtest.h>

#include <Cobalt/Utility/Random.hpp>

#include <limits>
#include <vector>

TEST(RandomTest, DefaultConstructedHasDeterministicInitialState) {
    co::Random rng1;
    co::Random rng2;

    for (int i = 0; i < 16; ++i) {
        EXPECT_EQ(rng1.next(), rng2.next());
    }
}

TEST(RandomTest, SameSeedProducesIdenticalSequence) {
    co::Random rng1;
    co::Random rng2;
    rng1.seed(123456789ULL);
    rng2.seed(123456789ULL);

    for (int i = 0; i < 64; ++i) {
        EXPECT_EQ(rng1.next(), rng2.next());
    }
}

TEST(RandomTest, ReseedingReplaysExactSequence) {
    co::Random rng;
    rng.seed(42ULL);

    std::vector<co::u64> firstRun;
    for (int i = 0; i < 32; ++i) {
        firstRun.push_back(rng.next());
    }

    rng.seed(42ULL);
    for (int i = 0; i < 32; ++i) {
        EXPECT_EQ(rng.next(), firstRun[i]);
    }
}

TEST(RandomTest, DifferentSeedsProduceDifferentSequences) {
    co::Random rng1;
    co::Random rng2;
    rng1.seed(0ULL);
    rng2.seed(1ULL);

    EXPECT_NE(rng1.next(), rng2.next());
}

TEST(RandomTest, MatchesExpectedLcgRecurrenceAndHandlesMaxSeed) {
    static constexpr co::u64 a = 2862933555777941757ULL;
    static constexpr co::u64 c = 3037000493ULL;

    const co::u64 seeds[] = { 0ULL, 1ULL, 0xDEADBEEFCAFEBABEULL, std::numeric_limits<co::u64>::max() };
    for (co::u64 s : seeds) {
        co::Random rng;
        rng.seed(s);

        co::u64 expected = s;
        for (int i = 0; i < 16; ++i) {
            expected = a * expected + c;
            EXPECT_EQ(rng.next(), expected);
        }
    }
}
