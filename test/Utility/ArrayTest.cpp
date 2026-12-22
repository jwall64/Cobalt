#include <gtest/gtest.h>

#include <Cobalt/Utility/Array.hpp>

#include <iterator>
#include <string>
#include <type_traits>

TEST(ArrayTest, AggregateInitializationAndDeductionGuide) {
    co::Array arr{ 1, 2, 3, 4 };
    static_assert(std::is_same_v<decltype(arr), co::Array<int, 4>>);

    EXPECT_EQ(arr.size(), 4u);
    EXPECT_EQ(arr[0], 1);
    EXPECT_EQ(arr[1], 2);
    EXPECT_EQ(arr[2], 3);
    EXPECT_EQ(arr[3], 4);
}

TEST(ArrayTest, IndexingReadsAndMutatesElements) {
    co::Array<int, 3> arr{ 10, 20, 30 };

    arr[1] = 200;
    EXPECT_EQ(arr[1], 200);
    EXPECT_EQ(arr.data[1], 200);

    const co::Array<int, 3>& constArr = arr;
    EXPECT_EQ(constArr.size(), 3u);
    EXPECT_EQ(constArr[0], 10);
    EXPECT_EQ(constArr[1], 200);
    EXPECT_EQ(constArr[2], 30);
}

TEST(ArrayTest, ConvertsToSpanAndConstSpan) {
    static_assert(std::is_convertible_v<co::Array<int, 3>&, co::Span<int>>);
    static_assert(std::is_convertible_v<const co::Array<int, 3>&, co::ConstSpan<int>>);

    co::Array<int, 3> arr{ 1, 2, 3 };

    co::Span<int> implicitSpan = arr;
    EXPECT_EQ(implicitSpan.length(), 3u);
    EXPECT_EQ(implicitSpan.data(), arr.data);
    implicitSpan[0] = 42;
    EXPECT_EQ(arr[0], 42);

    co::Span<int> explicitSpan = arr.span();
    EXPECT_EQ(explicitSpan.length(), 3u);
    EXPECT_EQ(explicitSpan.data(), arr.data);

    const co::Array<int, 3>& constArr = arr;
    co::ConstSpan<int> implicitConstSpan = constArr;
    EXPECT_EQ(implicitConstSpan.length(), 3u);
    EXPECT_EQ(implicitConstSpan.data(), arr.data);
    EXPECT_EQ(implicitConstSpan[0], 42);

    co::ConstSpan<int> explicitConstSpan = constArr.span();
    EXPECT_EQ(explicitConstSpan.length(), 3u);
    EXPECT_EQ(explicitConstSpan.data(), arr.data);

    co::ConstSpan<int> namedConstSpan = constArr.constSpan();
    EXPECT_EQ(namedConstSpan.length(), 3u);
    EXPECT_EQ(namedConstSpan.data(), arr.data);
}

TEST(ArrayTest, IteratesOverAllElements) {
    co::Array<int, 4> arr{ 1, 2, 3, 4 };

    EXPECT_EQ(std::distance(arr.begin(), arr.end()), 4);
    for (int& value : arr) {
        value *= 2;
    }

    const co::Array<int, 4>& constArr = arr;
    EXPECT_EQ(std::distance(constArr.begin(), constArr.end()), 4);

    int sum = 0;
    for (int value : constArr) {
        sum += value;
    }
    EXPECT_EQ(sum, 20);
}

TEST(ArrayTest, ContainsChecksElementPresence) {
    co::Array<int, 3> arr{ 5, 10, 15 };

    EXPECT_TRUE(arr.contains(5));
    EXPECT_TRUE(arr.contains(10));
    EXPECT_TRUE(arr.contains(15));
    EXPECT_FALSE(arr.contains(0));
    EXPECT_FALSE(arr.contains(20));
}

TEST(ArrayTest, SupportsNonTrivialTypes) {
    co::Array<std::string, 2> arr{ "alpha", "beta" };

    EXPECT_EQ(arr.size(), 2u);
    EXPECT_TRUE(arr.contains(std::string("alpha")));
    EXPECT_FALSE(arr.contains(std::string("gamma")));
    arr[1] = "updated";
    EXPECT_EQ(arr[1], "updated");
}

TEST(ArrayTest, UsableInConstantExpressions) {
    constexpr co::Array<int, 3> arr{ 1, 2, 3 };

    static_assert(arr.size() == 3);
    static_assert(arr[0] == 1);
    static_assert(arr[2] == 3);
    static_assert(arr.span().length() == 3);
    static_assert(arr.constSpan()[1] == 2);
    static_assert(arr.contains(2));
    static_assert(!arr.contains(9));
    SUCCEED();
}
