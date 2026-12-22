#include <gtest/gtest.h>

#include <Cobalt/Utility/Sort.hpp>

#include <string>
#include <vector>

TEST(SortTest, EmptyAndSingleElementAreNoOps) {
    co::Span<int> empty;
    co::quicksort(empty);
    EXPECT_EQ(empty.length(), 0u);

    int single[] = { 42 };
    co::quicksort(co::Span<int>(single, 1));
    EXPECT_EQ(single[0], 42);
}

TEST(SortTest, SortsTwoElementsInBothOrders) {
    int sorted[] = { 1, 2 };
    co::quicksort(co::Span<int>(sorted, 2));
    EXPECT_EQ(sorted[0], 1);
    EXPECT_EQ(sorted[1], 2);

    int reversed[] = { 2, 1 };
    co::quicksort(co::Span<int>(reversed, 2));
    EXPECT_EQ(reversed[0], 1);
    EXPECT_EQ(reversed[1], 2);
}

TEST(SortTest, SortsUnsortedIntegersIncludingPivotAtZeroAndEnd) {
    int values[] = { 9, 3, 7, 1, 5, 8, 2, 6, 4 };
    co::quicksort(co::Span<int>(values, 9));

    for (int i = 0; i < 9; ++i) {
        EXPECT_EQ(values[i], i + 1);
    }

    // Pivot lands at index 0 (smallest element at the end).
    int pivotZero[] = { 5, 4, 3, 2, 1 };
    co::quicksort(co::Span<int>(pivotZero, 5));
    for (int i = 0; i < 5; ++i) {
        EXPECT_EQ(pivotZero[i], i + 1);
    }

    // Pivot lands at last index (already sorted).
    int alreadySorted[] = { 1, 2, 3, 4, 5 };
    co::quicksort(co::Span<int>(alreadySorted, 5));
    for (int i = 0; i < 5; ++i) {
        EXPECT_EQ(alreadySorted[i], i + 1);
    }
}

TEST(SortTest, HandlesDuplicatesAndAllEqualElements) {
    int dupes[] = { 4, 2, 4, 1, 3, 2, 1, 4, 3 };
    co::quicksort(co::Span<int>(dupes, 9));

    const int expected[] = { 1, 1, 2, 2, 3, 3, 4, 4, 4 };
    for (int i = 0; i < 9; ++i) {
        EXPECT_EQ(dupes[i], expected[i]);
    }

    int allEqual[] = { 7, 7, 7, 7, 7 };
    co::quicksort(co::Span<int>(allEqual, 5));
    for (int v : allEqual) {
        EXPECT_EQ(v, 7);
    }
}

TEST(SortTest, HandlesNegativeNumbers) {
    int values[] = { -5, 10, -100, 0, 3, -1, 42 };
    co::quicksort(co::Span<int>(values, 7));

    const int expected[] = { -100, -5, -1, 0, 3, 10, 42 };
    for (int i = 0; i < 7; ++i) {
        EXPECT_EQ(values[i], expected[i]);
    }
}

TEST(SortTest, SupportsCustomComparatorAndCapturingLambda) {
    int values[] = { 3, 1, 4, 1, 5, 9, 2, 6 };
    co::FunctionRef<i32(const int&, const int&)> descending = [](const int& a, const int& b) -> i32 {
        return a > b;
    };
    co::quicksort(co::Span<int>(values, 8), descending);

    const int expected[] = { 9, 6, 5, 4, 3, 2, 1, 1 };
    for (int i = 0; i < 8; ++i) {
        EXPECT_EQ(values[i], expected[i]);
    }

    // Indirect sort using a capturing comparator (matches Windows Process.cpp usage).
    const std::vector<std::string> keys = { "delta", "alpha", "charlie", "bravo" };
    usize indices[] = { 0, 1, 2, 3 };
    auto cmp = [&](const usize& i1, const usize& i2) -> i32 {
        return keys[i1] < keys[i2];
    };
    co::quicksort(co::Span<usize>(indices, 4), cmp);

    EXPECT_EQ(keys[indices[0]], "alpha");
    EXPECT_EQ(keys[indices[1]], "bravo");
    EXPECT_EQ(keys[indices[2]], "charlie");
    EXPECT_EQ(keys[indices[3]], "delta");
}

TEST(SortTest, SupportsNonTrivialTypes) {
    std::string words[] = { "pear", "apple", "orange", "banana", "grape" };
    co::quicksort(co::Span<std::string>(words, 5));

    const std::string expected[] = { "apple", "banana", "grape", "orange", "pear" };
    for (int i = 0; i < 5; ++i) {
        EXPECT_EQ(words[i], expected[i]);
    }
}
