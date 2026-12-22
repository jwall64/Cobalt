#include <gtest/gtest.h>

#include <Cobalt/Utility/UUID.hpp>

#include "../Core/TestWriter.hpp"

#include <string>

TEST(UUIDTest, VersionAndEquality) {
    constexpr co::UUID v4{ 0x0123456789ab4defULL, 0x8000000000000001ULL };
    constexpr co::UUID v4Copy{ 0x0123456789ab4defULL, 0x8000000000000001ULL };
    constexpr co::UUID diffMsb{ 0x0123456789ab7defULL, 0x8000000000000001ULL };
    constexpr co::UUID diffLsb{ 0x0123456789ab4defULL, 0x8000000000000002ULL };

    static_assert(v4.version() == 4);
    static_assert(diffMsb.version() == 7);
    static_assert(v4 == v4Copy);
    static_assert(!(v4 == diffMsb));
    static_assert(!(v4 == diffLsb));

    EXPECT_EQ(v4.version(), 4u);
    EXPECT_EQ(diffMsb.version(), 7u);
    EXPECT_EQ(v4, v4Copy);
    EXPECT_FALSE(v4 == diffMsb);
    EXPECT_FALSE(v4 == diffLsb);
}

TEST(UUIDTest, GenerateV4SetsVersionVariantAndIsDeterministicForSeed) {
    co::Random rng1;
    rng1.seed(123456789ULL);
    co::UUID a = co::UUID::generateV4(rng1);

    co::Random rng2;
    rng2.seed(123456789ULL);
    co::UUID b = co::UUID::generateV4(rng2);

    co::Random rng3;
    rng3.seed(987654321ULL);
    co::UUID c = co::UUID::generateV4(rng3);

    EXPECT_EQ(a, b);
    EXPECT_FALSE(a == c);

    EXPECT_EQ(a.version(), 4u);
    EXPECT_EQ((a.lsb >> 62) & 0x3ULL, 0x2ULL);
    EXPECT_EQ(c.version(), 4u);
    EXPECT_EQ((c.lsb >> 62) & 0x3ULL, 0x2ULL);

    // Default overload also produces valid V4 UUID.
    co::UUID def = co::UUID::generateV4();
    EXPECT_EQ(def.version(), 4u);
    EXPECT_EQ((def.lsb >> 62) & 0x3ULL, 0x2ULL);
}

TEST(UUIDTest, GenerateV7SetsVersionVariantAndTimestamp) {
    co::Random rng;
    rng.seed(42ULL);

    co::u64 before = co::getCurrentTime();
    co::UUID id = co::UUID::generateV7(rng);
    co::u64 after = co::getCurrentTime();

    EXPECT_EQ(id.version(), 7u);
    EXPECT_EQ((id.lsb >> 62) & 0x3ULL, 0x2ULL);

    co::u64 embeddedTime = id.msb >> 16;
    EXPECT_GE(embeddedTime, before & 0x0000FFFFFFFFFFFFULL);
    EXPECT_LE(embeddedTime, after & 0x0000FFFFFFFFFFFFULL);

    // Default overload also produces valid V7 UUID with current timestamp.
    before = co::getCurrentTime();
    co::UUID def = co::UUID::generateV7();
    after = co::getCurrentTime();

    EXPECT_EQ(def.version(), 7u);
    EXPECT_EQ((def.lsb >> 62) & 0x3ULL, 0x2ULL);
    embeddedTime = def.msb >> 16;
    EXPECT_GE(embeddedTime, before & 0x0000FFFFFFFFFFFFULL);
    EXPECT_LE(embeddedTime, after & 0x0000FFFFFFFFFFFFULL);
}

TEST(UUIDTest, WriteFormatsCanonicalHexAndHyphens) {
    {
        co::UUID id{ 0x0123456789abcdefULL, 0xfedcba9876543210ULL };
        co_test::StringWriter writer;
        ASSERT_EQ(co::write(id, writer).value, co::Result::SUCCESS);
        EXPECT_EQ(writer.output, "01234567-89ab-cdef-fedc-ba9876543210");
    }

    {
        co::UUID zero{ 0ULL, 0ULL };
        co_test::StringWriter writer;
        ASSERT_EQ(co::write(zero, writer).value, co::Result::SUCCESS);
        EXPECT_EQ(writer.output, "00000000-0000-0000-0000-000000000000");
    }

    {
        co::UUID maxId{ 0xffffffffffffffffULL, 0xffffffffffffffffULL };
        co_test::StringWriter writer;
        ASSERT_EQ(co::write(maxId, writer).value, co::Result::SUCCESS);
        EXPECT_EQ(writer.output, "ffffffff-ffff-ffff-ffff-ffffffffffff");
    }
}

TEST(UUIDTest, WritePropagatesWriterError) {
    co::UUID id{ 0x0123456789abcdefULL, 0xfedcba9876543210ULL };
    char smallBuf[16] = {};
    co::BufferStream stream(smallBuf, sizeof(smallBuf));
    EXPECT_EQ(co::write(id, stream).value, co::Result::OUT_OF_MEMORY);
}
