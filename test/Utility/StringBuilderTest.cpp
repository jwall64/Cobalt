#include <gtest/gtest.h>

#include <Cobalt/Utility/StringBuilder.hpp>

#include "../Core/TestWriter.hpp"

#include <cstring>
#include <limits>
#include <string>

TEST(StringBuilderTest, EmptyBuildProducesEmptyStringAtAllocatorOffset) {
    char buffer[64] = {};
    co::InPlaceAllocator inPlace(buffer, sizeof(buffer));
    co::LinearAllocator alloc = inPlace.asAllocator();

    // Seed allocator with prior data so its starting index is non-zero.
    ASSERT_EQ(alloc.write("PREFIX", 6).value, co::Result::SUCCESS);

    co::StringBuilder sb(alloc);
    EXPECT_EQ(sb.length(), 0u);
    EXPECT_EQ(sb.allocator()->impl(), alloc.impl());

    co::StringView out;
    ASSERT_EQ(sb.build(&out).value, co::Result::SUCCESS);
    EXPECT_EQ(out.length(), 0u);
    EXPECT_EQ(out.data(), buffer + 6);
}

TEST(StringBuilderTest, AppendAndChainingBuildExpectedOutput) {
    char buffer[128] = {};
    co::InPlaceAllocator alloc(buffer, sizeof(buffer));
    co::StringBuilder sb(alloc);

    sb.append("value=")
      .append(42)
      .append(", ok=")
      .append(true)
      .append('!');

    EXPECT_EQ(sb.length(), 18u);

    co::StringView out;
    ASSERT_EQ(sb.build(&out).value, co::Result::SUCCESS);
    EXPECT_EQ(std::string(out.data(), out.length()), "value=42, ok=true!");
}

TEST(StringBuilderTest, AppendEmptyStringIsNoOp) {
    char buffer[64] = {};
    co::InPlaceAllocator alloc(buffer, sizeof(buffer));
    co::StringBuilder sb(alloc);

    ASSERT_EQ(sb.appendChecked(co::StringView("", 0)).value, co::Result::SUCCESS);
    EXPECT_EQ(sb.length(), 0u);

    ASSERT_EQ(sb.appendChecked("abc").value, co::Result::SUCCESS);
    ASSERT_EQ(sb.appendChecked("").value, co::Result::SUCCESS);
    EXPECT_EQ(sb.length(), 3u);

    co::StringView out;
    ASSERT_EQ(sb.build(&out).value, co::Result::SUCCESS);
    EXPECT_EQ(std::string(out.data(), out.length()), "abc");
}

TEST(StringBuilderTest, BuildNullTerminatedSetsFlagAndTerminatesBuffer) {
    char buffer[64];
    std::memset(buffer, 'X', sizeof(buffer));
    co::InPlaceAllocator inPlace(buffer, sizeof(buffer));
    co::LinearAllocator alloc = inPlace.asAllocator();

    // Non-zero starting offset in allocator.
    ASSERT_EQ(alloc.write("PRE", 3).value, co::Result::SUCCESS);

    // Empty builder null termination.
    co::StringBuilder emptySb(alloc);
    co::StringView emptyOut;
    ASSERT_EQ(emptySb.buildNullTerminated(&emptyOut).value, co::Result::SUCCESS);
    EXPECT_EQ(emptyOut.length(), 0u);
    EXPECT_TRUE(emptyOut.nullTerminated());
    EXPECT_EQ(emptyOut.data()[0], '\0');

    // Non-empty builder null termination.
    co::StringBuilder sb(alloc);
    sb.append("hello");
    co::StringView out;
    ASSERT_EQ(sb.buildNullTerminated(&out).value, co::Result::SUCCESS);
    EXPECT_EQ(out.length(), 5u);
    EXPECT_TRUE(out.nullTerminated());
    EXPECT_STREQ(out.data(), "hello");
    EXPECT_EQ(out.data()[5], '\0');
}

TEST(StringBuilderTest, NullTerminateHelperExcludesTerminatorFromLength) {
    char buffer[64];
    std::memset(buffer, 'Z', sizeof(buffer));
    co::InPlaceAllocator inPlace(buffer, sizeof(buffer));
    co::AllocationFrame frame(inPlace.asAllocator());

    co::StringView input("cobalt", 6, false);
    co::StringView out;
    ASSERT_EQ(co::StringBuilder::nullTerminate(input, &out, &frame).value, co::Result::SUCCESS);
    EXPECT_EQ(out.length(), 6u);
    EXPECT_TRUE(out.nullTerminated());
    EXPECT_EQ(out.data()[6], '\0');
    EXPECT_STREQ(out.data(), "cobalt");
}

TEST(StringBuilderTest, ReplaceSingleAndMultiCharacterValues) {
    char buffer[128] = {};
    co::InPlaceAllocator alloc(buffer, sizeof(buffer));

    {
        co::StringBuilder sb(alloc);
        sb.append("a-b-c");
        sb.replace('-', "_");

        co::StringView out;
        ASSERT_EQ(sb.build(&out).value, co::Result::SUCCESS);
        EXPECT_EQ(std::string(out.data(), out.length()), "a_b_c");
    }

    {
        co::StringBuilder sb(alloc);
        sb.append("a/b/c/");
        ASSERT_EQ(sb.replaceChecked('/', "::").value, co::Result::SUCCESS);

        co::StringView out;
        ASSERT_EQ(sb.build(&out).value, co::Result::SUCCESS);
        EXPECT_EQ(std::string(out.data(), out.length()), "a::b::c::");
        EXPECT_EQ(sb.length(), 9u);
    }

    // Replacement containing oldValue must not loop infinitely.
    {
        co::StringBuilder sb(alloc);
        sb.append("x+y");
        ASSERT_EQ(sb.replaceChecked('+', "++").value, co::Result::SUCCESS);

        co::StringView out;
        ASSERT_EQ(sb.build(&out).value, co::Result::SUCCESS);
        EXPECT_EQ(std::string(out.data(), out.length()), "x++y");
    }
}

TEST(StringBuilderTest, ReplaceWithEmptyStringRemovesOccurrences) {
    char buffer[64] = {};
    co::InPlaceAllocator inPlace(buffer, sizeof(buffer));
    co::LinearAllocator alloc = inPlace.asAllocator();

    co::StringBuilder sb(alloc);
    sb.append("a-b-c-");
    usize indexBefore = alloc.index();
    ASSERT_EQ(sb.replaceChecked('-', co::StringView(nullptr, 0)).value, co::Result::SUCCESS);

    co::StringView out;
    ASSERT_EQ(sb.build(&out).value, co::Result::SUCCESS);
    EXPECT_EQ(sb.length(), 3u);
    EXPECT_EQ(std::string(out.data(), out.length()), "abc");
    EXPECT_EQ(alloc.index(), indexBefore - 3u);

    // Removing all characters yields empty string.
    ASSERT_EQ(sb.replaceChecked('a', "").value, co::Result::SUCCESS);
    ASSERT_EQ(sb.replaceChecked('b', "").value, co::Result::SUCCESS);
    ASSERT_EQ(sb.replaceChecked('c', "").value, co::Result::SUCCESS);
    EXPECT_EQ(sb.length(), 0u);
    ASSERT_EQ(sb.build(&out).value, co::Result::SUCCESS);
    EXPECT_EQ(out.length(), 0u);
}

TEST(StringBuilderTest, ReplaceRespectsStartIndexAndEdgeCases) {
    char buffer[64] = {};
    co::InPlaceAllocator alloc(buffer, sizeof(buffer));

    co::StringBuilder sb(alloc);
    // Replace on empty builder is a no-op.
    ASSERT_EQ(sb.replaceChecked('a', "bb").value, co::Result::SUCCESS);
    EXPECT_EQ(sb.length(), 0u);

    sb.append("a-a-a");
    sb.replace('-', ":", 2);

    co::StringView out;
    ASSERT_EQ(sb.build(&out).value, co::Result::SUCCESS);
    EXPECT_EQ(std::string(out.data(), out.length()), "a-a:a");

    // Start index past end is a no-op.
    ASSERT_EQ(sb.replaceChecked('a', "ZZ", 100).value, co::Result::SUCCESS);
    ASSERT_EQ(sb.build(&out).value, co::Result::SUCCESS);
    EXPECT_EQ(std::string(out.data(), out.length()), "a-a:a");

    // No matching character is a no-op.
    ASSERT_EQ(sb.replaceChecked('?', "!!!").value, co::Result::SUCCESS);
    ASSERT_EQ(sb.build(&out).value, co::Result::SUCCESS);
    EXPECT_EQ(std::string(out.data(), out.length()), "a-a:a");
}

TEST(StringBuilderTest, RetainAndRetainLastTrimAndValidateBounds) {
    char buffer[64] = {};
    co::InPlaceAllocator inPlace(buffer, sizeof(buffer));
    co::LinearAllocator alloc = inPlace.asAllocator();

    co::StringBuilder sb(alloc);
    sb.append("0123456789");

    // Reject out-of-bounds and overflowing ranges.
    EXPECT_EQ(sb.retain(8, 5).value, co::Result::INVALID_ARGUMENT);
    EXPECT_EQ(sb.retain(std::numeric_limits<usize>::max(), 1).value, co::Result::INVALID_ARGUMENT);
    EXPECT_EQ(sb.retainLast(11).value, co::Result::INVALID_ARGUMENT);

    // Retaining entire range succeeds without error.
    ASSERT_EQ(sb.retain(0, 10).value, co::Result::SUCCESS);
    EXPECT_EQ(sb.length(), 10u);

    // Retain middle slice and verify allocator shrunk.
    ASSERT_EQ(sb.retain(2, 6).value, co::Result::SUCCESS);
    EXPECT_EQ(sb.length(), 6u);
    EXPECT_EQ(alloc.index(), 6u);

    co::StringView out;
    ASSERT_EQ(sb.build(&out).value, co::Result::SUCCESS);
    EXPECT_EQ(std::string(out.data(), out.length()), "234567");

    // RetainLast keeps trailing characters.
    ASSERT_EQ(sb.retainLast(3).value, co::Result::SUCCESS);
    EXPECT_EQ(sb.length(), 3u);
    ASSERT_EQ(sb.build(&out).value, co::Result::SUCCESS);
    EXPECT_EQ(std::string(out.data(), out.length()), "567");

    // Retain zero length empties the builder.
    ASSERT_EQ(sb.retain(1, 0).value, co::Result::SUCCESS);
    EXPECT_EQ(sb.length(), 0u);
    EXPECT_EQ(alloc.index(), 0u);
}

TEST(StringBuilderTest, RetainOnEmptyNullAllocatorSucceedsForZeroLength) {
    co::InPlaceAllocator alloc(nullptr, 0);
    co::StringBuilder sb(alloc);
    EXPECT_EQ(sb.retain(0, 0).value, co::Result::SUCCESS);
    EXPECT_EQ(sb.retain(0, 1).value, co::Result::INVALID_ARGUMENT);
}

TEST(StringBuilderTest, WriterInterfaceAndIdentification) {
    char buffer[64] = {};
    co::InPlaceAllocator alloc(buffer, sizeof(buffer));
    co::StringBuilder sb(alloc);

    co::Writer w = sb;
    EXPECT_TRUE(co::StringBuilder::isStringBuilderWriter(w));

    co_test::StringWriter other;
    EXPECT_FALSE(co::StringBuilder::isStringBuilderWriter(other));

    co::NullStream nullStream;
    EXPECT_FALSE(co::StringBuilder::isStringBuilderWriter(nullStream));

    usize written = 0;
    ASSERT_EQ(w.write("hello", 5, &written).value, co::Result::SUCCESS);
    EXPECT_EQ(written, 5u);
    ASSERT_EQ(w.writeString(" world").value, co::Result::SUCCESS);

    co::StringView out;
    ASSERT_EQ(sb.build(&out).value, co::Result::SUCCESS);
    EXPECT_EQ(std::string(out.data(), out.length()), "hello world");
}

TEST(StringBuilderTest, PropagatesOutOfMemoryAcrossOperations) {
    char buffer[6] = {};
    co::InPlaceAllocator alloc(buffer, sizeof(buffer));
    co::StringBuilder sb(alloc);

    ASSERT_EQ(sb.appendChecked("abcd").value, co::Result::SUCCESS);

    // Expanding replace exceeds 6-byte buffer and must latch the error.
    EXPECT_EQ(sb.replaceChecked('a', "AAAA").value, co::Result::OUT_OF_MEMORY);

    co::StringView out;
    EXPECT_EQ(sb.build(&out).value, co::Result::OUT_OF_MEMORY);
    EXPECT_EQ(sb.buildNullTerminated(&out).value, co::Result::OUT_OF_MEMORY);
    EXPECT_EQ(sb.appendChecked('z').value, co::Result::OUT_OF_MEMORY);
    EXPECT_EQ(sb.replaceChecked('b', "B").value, co::Result::OUT_OF_MEMORY);
    EXPECT_EQ(sb.retain(0, 1).value, co::Result::OUT_OF_MEMORY);
}
