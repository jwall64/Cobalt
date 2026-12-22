#include <gtest/gtest.h>

#include <Cobalt/Utility/Either.hpp>

#include <cstdint>
#include <string>
#include <type_traits>
#include <utility>

namespace {

struct TrackedLeft {
    static inline int constructed = 0;
    static inline int copied = 0;
    static inline int moved = 0;
    static inline int destroyed = 0;

    int value;

    explicit TrackedLeft(int v = 0) : value(v) { ++constructed; }
    TrackedLeft(const TrackedLeft& other) : value(other.value) { ++copied; }
    TrackedLeft(TrackedLeft&& other) noexcept : value(other.value) {
        other.value = -1;
        ++moved;
    }
    ~TrackedLeft() { ++destroyed; }

    static void reset() {
        constructed = 0;
        copied = 0;
        moved = 0;
        destroyed = 0;
    }
    static int liveCount() {
        return constructed + copied + moved - destroyed;
    }
};

struct TrackedRight {
    static inline int constructed = 0;
    static inline int copied = 0;
    static inline int moved = 0;
    static inline int destroyed = 0;

    int value;

    explicit TrackedRight(int v = 0) : value(v) { ++constructed; }
    TrackedRight(const TrackedRight& other) : value(other.value) { ++copied; }
    TrackedRight(TrackedRight&& other) noexcept : value(other.value) {
        other.value = -1;
        ++moved;
    }
    ~TrackedRight() { ++destroyed; }

    static void reset() {
        constructed = 0;
        copied = 0;
        moved = 0;
        destroyed = 0;
    }
    static int liveCount() {
        return constructed + copied + moved - destroyed;
    }
};

struct alignas(16) OverAligned {
    co::u64 lo;
    co::u64 hi;
};

} // namespace

TEST(EitherTest, DefaultConstructsTrivialLeft) {
    co::Either<int, std::string> either;

    EXPECT_TRUE(either.hasLeft());
    EXPECT_FALSE(either.hasRight());
    ASSERT_NE(either.left(), nullptr);
    EXPECT_EQ(*either.left(), 0);
    EXPECT_EQ(either.right(), nullptr);

    const auto& constEither = either;
    ASSERT_NE(constEither.left(), nullptr);
    EXPECT_EQ(*constEither.left(), 0);
    EXPECT_EQ(constEither.right(), nullptr);

    static_assert(!std::is_default_constructible_v<co::Either<std::string, int>>);
}

TEST(EitherTest, ConstructsFromLeftAndRightLvaluesAndRvalues) {
    const int lv = 42;
    const std::string rv = "hello";

    co::Either<int, std::string> fromLeftCopy(lv);
    EXPECT_TRUE(fromLeftCopy.hasLeft());
    EXPECT_FALSE(fromLeftCopy.hasRight());
    ASSERT_NE(fromLeftCopy.left(), nullptr);
    EXPECT_EQ(*fromLeftCopy.left(), 42);
    EXPECT_EQ(fromLeftCopy.right(), nullptr);

    co::Either<int, std::string> fromRightCopy(rv);
    EXPECT_FALSE(fromRightCopy.hasLeft());
    EXPECT_TRUE(fromRightCopy.hasRight());
    EXPECT_EQ(fromRightCopy.left(), nullptr);
    ASSERT_NE(fromRightCopy.right(), nullptr);
    EXPECT_EQ(*fromRightCopy.right(), "hello");

    co::Either<int, std::string> fromLeftMove(int(0x12345678));
    EXPECT_TRUE(fromLeftMove.hasLeft());
    EXPECT_FALSE(fromLeftMove.hasRight());
    ASSERT_NE(fromLeftMove.left(), nullptr);
    EXPECT_EQ(*fromLeftMove.left(), 0x12345678);

    co::Either<int, std::string> fromRightMove(std::string("rvalue string"));
    EXPECT_FALSE(fromRightMove.hasLeft());
    EXPECT_TRUE(fromRightMove.hasRight());
    EXPECT_EQ(fromRightMove.left(), nullptr);
    ASSERT_NE(fromRightMove.right(), nullptr);
    EXPECT_EQ(*fromRightMove.right(), "rvalue string");
}

TEST(EitherTest, CopyAndMoveConstructionPreserveSideAndValue) {
    co::Either<int, std::string> leftOrig(99);
    co::Either<int, std::string> leftCopy(leftOrig);
    ASSERT_TRUE(leftCopy.hasLeft());
    EXPECT_EQ(*leftCopy.left(), 99);

    co::Either<int, std::string> leftMove(std::move(leftCopy));
    ASSERT_TRUE(leftMove.hasLeft());
    EXPECT_EQ(*leftMove.left(), 99);

    co::Either<int, std::string> rightOrig(std::string("world"));
    co::Either<int, std::string> rightCopy(rightOrig);
    ASSERT_TRUE(rightCopy.hasRight());
    EXPECT_EQ(*rightCopy.right(), "world");

    co::Either<int, std::string> rightMove(std::move(rightCopy));
    ASSERT_TRUE(rightMove.hasRight());
    EXPECT_EQ(*rightMove.right(), "world");
}

TEST(EitherTest, AssignmentOperatorsSwitchSidesAndHandleSelfAssignment) {
    co::Either<int, std::string> a(1);
    co::Either<int, std::string> b(std::string("two"));

    // Copy assign across sides.
    a = b;
    ASSERT_TRUE(a.hasRight());
    EXPECT_EQ(*a.right(), "two");

    // Self copy assign.
    a = a;
    ASSERT_TRUE(a.hasRight());
    EXPECT_EQ(*a.right(), "two");

    // Move assign across sides.
    co::Either<int, std::string> c(7);
    a = std::move(c);
    ASSERT_TRUE(a.hasLeft());
    EXPECT_EQ(*a.left(), 7);

    // Self move assign.
    a = std::move(a);
    ASSERT_TRUE(a.hasLeft());
    EXPECT_EQ(*a.left(), 7);

    // Assign from L/R lvalues and rvalues.
    const std::string s = "assigned copy";
    a = s;
    ASSERT_TRUE(a.hasRight());
    EXPECT_EQ(*a.right(), "assigned copy");

    const int n = 123;
    a = n;
    ASSERT_TRUE(a.hasLeft());
    EXPECT_EQ(*a.left(), 123);

    a = std::string("assigned move");
    ASSERT_TRUE(a.hasRight());
    EXPECT_EQ(*a.right(), "assigned move");

    a = 456;
    ASSERT_TRUE(a.hasLeft());
    EXPECT_EQ(*a.left(), 456);
}

TEST(EitherTest, SelfAssignmentFromActiveMemberDoesNotDestroySource) {
    co::Either<std::string, int> either(std::string("keep me intact and heap allocated"));
    either = *either.left();
    ASSERT_TRUE(either.hasLeft());
    EXPECT_EQ(*either.left(), "keep me intact and heap allocated");

    co::Either<int, std::string> eitherRight(std::string("keep right intact and heap allocated"));
    eitherRight = *eitherRight.right();
    ASSERT_TRUE(eitherRight.hasRight());
    EXPECT_EQ(*eitherRight.right(), "keep right intact and heap allocated");
}

TEST(EitherTest, TracksConstructionAndDestructionWithoutLeaks) {
    TrackedLeft::reset();
    TrackedRight::reset();

    {
        co::Either<TrackedLeft, TrackedRight> e(TrackedLeft(10));
        EXPECT_EQ(TrackedLeft::liveCount(), 1);
        EXPECT_EQ(TrackedRight::liveCount(), 0);
        EXPECT_EQ(e.left()->value, 10);

        e = TrackedRight(20);
        EXPECT_EQ(TrackedLeft::liveCount(), 0);
        EXPECT_EQ(TrackedRight::liveCount(), 1);
        EXPECT_EQ(e.right()->value, 20);

        co::Either<TrackedLeft, TrackedRight> eCopy(e);
        EXPECT_EQ(TrackedLeft::liveCount(), 0);
        EXPECT_EQ(TrackedRight::liveCount(), 2);
        EXPECT_EQ(eCopy.right()->value, 20);

        co::Either<TrackedLeft, TrackedRight> eMove(std::move(eCopy));
        EXPECT_EQ(TrackedLeft::liveCount(), 0);
        EXPECT_EQ(TrackedRight::liveCount(), 3);
        EXPECT_EQ(eMove.right()->value, 20);

        eMove = TrackedLeft(30);
        EXPECT_EQ(TrackedLeft::liveCount(), 1);
        EXPECT_EQ(TrackedRight::liveCount(), 2);
        EXPECT_EQ(eMove.left()->value, 30);
    }

    EXPECT_EQ(TrackedLeft::liveCount(), 0);
    EXPECT_EQ(TrackedRight::liveCount(), 0);
}

TEST(EitherTest, RespectsStorageAlignment) {
    co::Either<co::u8, OverAligned> either(OverAligned{ 1, 2 });

    ASSERT_TRUE(either.hasRight());
    EXPECT_EQ(reinterpret_cast<std::uintptr_t>(either.right()) % alignof(OverAligned), 0u);
    EXPECT_EQ(either.right()->lo, 1u);
    EXPECT_EQ(either.right()->hi, 2u);
}
