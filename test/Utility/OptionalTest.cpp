#include "Cobalt/Utility/FunctionRef.hpp"
#include <gtest/gtest.h>

#include <Cobalt/Utility/Optional.hpp>

#include <cstdint>
#include <string>
#include <utility>

namespace {

struct TrackedValue {
    static inline int constructed = 0;
    static inline int copied = 0;
    static inline int moved = 0;
    static inline int destroyed = 0;

    int value;

    explicit TrackedValue(int v = 0) : value(v) { ++constructed; }
    TrackedValue(const TrackedValue& other) : value(other.value) { ++copied; }
    TrackedValue(TrackedValue&& other) noexcept : value(other.value) {
        other.value = -1;
        ++moved;
    }
    ~TrackedValue() { ++destroyed; }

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

struct alignas(16) OverAlignedValue {
    co::u64 a;
    co::u64 b;
};

int doubleInt(int x) {
    return x * 2;
}

} // namespace

TEST(OptionalTest, DefaultConstructedIsEmpty) {
    co::Optional<int> opt;

    EXPECT_FALSE(opt.hasValue());
    EXPECT_DEATH(*opt, "");
    EXPECT_DEATH((void)opt.operator->(), "");
}

TEST(OptionalTest, ConstructsAndReadsFullValue) {
    const int lv = 0x12345678;
    co::Optional<int> fromCopy(lv);
    ASSERT_TRUE(fromCopy.hasValue());
    EXPECT_EQ(*fromCopy, 0x12345678);

    co::Optional<int> fromMove(0x76543210);
    ASSERT_TRUE(fromMove.hasValue());
    EXPECT_EQ(*fromMove, 0x76543210);

    co::Optional<std::string> strOpt(std::string("cobalt optional"));
    ASSERT_TRUE(strOpt.hasValue());
    EXPECT_EQ(*strOpt, "cobalt optional");
    EXPECT_EQ(strOpt->size(), 15u);
}

TEST(OptionalTest, CopyAndMoveConstruction) {
    co::Optional<std::string> empty;
    co::Optional<std::string> copyEmpty(empty);
    EXPECT_FALSE(copyEmpty.hasValue());

    co::Optional<std::string> moveEmpty(std::move(empty));
    EXPECT_FALSE(moveEmpty.hasValue());

    co::Optional<std::string> orig(std::string("hello"));
    co::Optional<std::string> copied(orig);
    ASSERT_TRUE(orig.hasValue());
    ASSERT_TRUE(copied.hasValue());
    EXPECT_EQ(*orig, "hello");
    EXPECT_EQ(*copied, "hello");

    co::Optional<std::string> moved(std::move(copied));
    ASSERT_TRUE(moved.hasValue());
    EXPECT_EQ(*moved, "hello");
    EXPECT_FALSE(copied.hasValue());
}

TEST(OptionalTest, AssignmentOperatorsAndSelfAssignment) {
    co::Optional<std::string> a;
    co::Optional<std::string> b(std::string("value b"));

    a = b;
    ASSERT_TRUE(a.hasValue());
    EXPECT_EQ(*a, "value b");

    // Self copy assignment.
    a = a;
    ASSERT_TRUE(a.hasValue());
    EXPECT_EQ(*a, "value b");

    // Self move assignment.
    a = std::move(a);
    ASSERT_TRUE(a.hasValue());
    EXPECT_EQ(*a, "value b");

    // Move assign from engaged to engaged.
    co::Optional<std::string> c(std::string("value c"));
    a = std::move(c);
    ASSERT_TRUE(a.hasValue());
    EXPECT_EQ(*a, "value c");
    EXPECT_FALSE(c.hasValue());

    // Copy assign from empty clears target.
    co::Optional<std::string> empty;
    a = empty;
    EXPECT_FALSE(a.hasValue());

    // Assign from T lvalue and rvalue.
    const std::string lv = "from lvalue";
    a = lv;
    ASSERT_TRUE(a.hasValue());
    EXPECT_EQ(*a, "from lvalue");

    a = std::string("from rvalue");
    ASSERT_TRUE(a.hasValue());
    EXPECT_EQ(*a, "from rvalue");
}

TEST(OptionalTest, SelfAssignmentFromDereferencedValueDoesNotDestroySource) {
    co::Optional<std::string> opt(std::string("keep this heap allocated string intact"));
    opt = *opt;
    ASSERT_TRUE(opt.hasValue());
    EXPECT_EQ(*opt, "keep this heap allocated string intact");
}

TEST(OptionalTest, TracksLifecycleWithoutLeaksOnMoveAndDestroy) {
    TrackedValue::reset();

    {
        co::Optional<TrackedValue> a(TrackedValue(10));
        EXPECT_EQ(TrackedValue::liveCount(), 1);

        co::Optional<TrackedValue> b(std::move(a));
        EXPECT_FALSE(a.hasValue());
        ASSERT_TRUE(b.hasValue());
        EXPECT_EQ(b->value, 10);
        EXPECT_EQ(TrackedValue::liveCount(), 1);

        co::Optional<TrackedValue> c(TrackedValue(20));
        EXPECT_EQ(TrackedValue::liveCount(), 2);

        c = std::move(b);
        EXPECT_FALSE(b.hasValue());
        ASSERT_TRUE(c.hasValue());
        EXPECT_EQ(c->value, 10);
        EXPECT_EQ(TrackedValue::liveCount(), 1);

        co::Optional<TrackedValue> empty;
        c = empty;
        EXPECT_FALSE(c.hasValue());
        EXPECT_EQ(TrackedValue::liveCount(), 0);
    }

    EXPECT_EQ(TrackedValue::liveCount(), 0);
}

TEST(OptionalTest, MapAndCastTransformValuesAndPreserveEmpty) {
    co::Optional<int> empty;

    EXPECT_FALSE(empty.map<int>(&doubleInt).hasValue());
    EXPECT_FALSE(empty.cast<double>().hasValue());

    co::Optional<int> value(21);
    co::Optional<int> mapped = value.map<int>(&doubleInt);
    ASSERT_TRUE(mapped.hasValue());
    EXPECT_EQ(*mapped, 42);

    co::Optional<double> casted = value.cast<double>();
    ASSERT_TRUE(casted.hasValue());
    EXPECT_DOUBLE_EQ(*casted, 21.0);
}

TEST(OptionalTest, RespectsAlignment) {
    co::Optional<OverAlignedValue> opt(OverAlignedValue{ 11, 22 });
    ASSERT_TRUE(opt.hasValue());
    EXPECT_EQ(reinterpret_cast<std::uintptr_t>(opt.operator->()) % alignof(OverAlignedValue), 0u);
    EXPECT_EQ(opt->a, 11u);
    EXPECT_EQ(opt->b, 22u);
}
