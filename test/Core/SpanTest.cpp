#include <gtest/gtest.h>

#include <Cobalt/Core/Span.hpp>

#include <iterator>
#include <type_traits>

TEST(SpanTest, ConstructionAndIndexing) {
    int data[] = { 1, 2, 3 };
    co::Span<int> span(data, 3);

    EXPECT_EQ(span.length(), 3u);
    EXPECT_EQ(span.data(), data);
    EXPECT_EQ(span[0], 1);
    EXPECT_EQ(span[2], 3);

    span[1] = 20;
    EXPECT_EQ(data[1], 20);

    const co::Span<int>& constSpan = span;
    EXPECT_EQ(constSpan[1], 20);
    EXPECT_EQ(constSpan.data(), data);
}

TEST(SpanTest, ConvertsToConstSpan) {
    static_assert(std::is_convertible_v<co::Span<int>, co::Span<const int>>);

    int data[] = { 1, 2 };
    const co::Span<int> span(data, 2);
    const co::Span<const int> constSpan = span;

    EXPECT_EQ(constSpan.length(), 2u);
    EXPECT_EQ(constSpan[0], 1);
    EXPECT_EQ(constSpan[1], 2);
}

TEST(SpanTest, IteratesOverAllElements) {
    int data[] = { 1, 2, 3 };
    const co::Span<int> span(data, 3);

    EXPECT_EQ(std::distance(span.begin(), span.end()), 3);

    int sum = 0;
    for (int value : span) {
        sum += value;
    }
    EXPECT_EQ(sum, 6);
}

TEST(SpanTest, SliceReturnsRequestedSubrange) {
    int data[] = { 0, 1, 2, 3, 4 };
    const co::Span<int> span(data, 5);

    const auto from = span.slice(2);
    EXPECT_EQ(from.length(), 3u);
    EXPECT_EQ(from.data(), data + 2);
    EXPECT_EQ(from[0], 2);

    const auto range = span.slice(1, 3);
    EXPECT_EQ(range.length(), 3u);
    EXPECT_EQ(range.data(), data + 1);
    EXPECT_EQ(range[2], 3);
}

TEST(SpanTest, SliceClampsLengthAndRejectsOutOfRangeStart) {
    int data[] = { 0, 1, 2, 3, 4 };
    const co::Span<int> span(data, 5);

    const auto clamped = span.slice(1, 100);
    EXPECT_EQ(clamped.length(), 4u);
    EXPECT_EQ(clamped[3], 4);

    const auto empty = span.slice(6);
    EXPECT_EQ(empty.length(), 0u);
    EXPECT_EQ(empty.data(), nullptr);
}

TEST(SpanTest, HeadAndTailLimitTheirSize) {
    int data[] = { 0, 1, 2, 3, 4 };
    const co::Span<int> span(data, 5);

    const auto head = span.head(2);
    EXPECT_EQ(head.length(), 2u);
    EXPECT_EQ(head.data(), data);
    EXPECT_EQ(span.head(100).length(), 5u);

    const auto tail = span.tail(2);
    EXPECT_EQ(tail.length(), 2u);
    EXPECT_EQ(tail.data(), data + 3);
    EXPECT_EQ(span.tail(100).length(), 5u);
}

TEST(SpanTest, ContainsChecksElementPresence) {
    int data[] = { 1, 2, 3 };
    const co::Span<int> span(data, 3);

    EXPECT_TRUE(span.contains(1));
    EXPECT_TRUE(span.contains(3));
    EXPECT_FALSE(span.contains(4));
}

TEST(SpanTest, ReinterpretConvertsElementType) {
    co::u32 data[] = { 0x12345678u, 0x9ABCDEF0u };
    co::Span<co::u32> span(data, 2);

    const co::Span<co::u8> bytes = span.reinterpret<co::u8>();

    EXPECT_EQ(bytes.length(), 2u * sizeof(co::u32));
    EXPECT_EQ(bytes.data(), reinterpret_cast<co::u8*>(data));
}

TEST(SpanTest, UsableInConstantExpressions) {
    static constexpr int values[] = { 1, 2, 3 };
    constexpr co::Span<const int> span(values, 3);

    static_assert(span.length() == 3);
    static_assert(span[0] == 1);
    static_assert(span.slice(1)[0] == 2);
    SUCCEED();
}
