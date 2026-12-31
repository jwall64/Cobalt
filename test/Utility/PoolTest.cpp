#include <gtest/gtest.h>

#include <Cobalt/Utility/Pool.hpp>

#include <limits>
#include <utility>
#include <vector>

namespace {

struct TestItem {
    co::u64 id;
    co::u32 x;
    co::u32 y;
};

struct SmallItem {
    co::u32 value;
};

struct TrackedItem {
    static inline int constructed = 0;
    static inline int destroyed = 0;

    int value;

    TrackedItem() : value(42) {
        ++constructed;
    }

    ~TrackedItem() {
        ++destroyed;
        value = -1;
    }

    static void reset() {
        constructed = 0;
        destroyed = 0;
    }
};

} // namespace

TEST(PoolTest, DefaultConstructedPoolIsEmptyAndRejectsOperations) {
    co::Pool<TestItem> pool;

    EXPECT_EQ(pool.capacity(), 0u);
    EXPECT_EQ(pool.count(), 0u);

    TestItem* ptr = nullptr;
    EXPECT_EQ(pool.push(&ptr).value, co::Result::OUT_OF_SPACE);
    EXPECT_EQ(ptr, nullptr);

    EXPECT_EQ(pool.pop(nullptr).value, co::Result::OUT_OF_BOUNDS);
    TestItem stackItem{};
    EXPECT_EQ(pool.pop(&stackItem).value, co::Result::OUT_OF_BOUNDS);

    EXPECT_FALSE(pool.begin() != pool.end());

    const co::Pool<TestItem>& constPool = pool;
    EXPECT_EQ(constPool.capacity(), 0u);
    EXPECT_EQ(constPool.count(), 0u);
    EXPECT_FALSE(constPool.begin() != constPool.end());
}

TEST(PoolTest, CreateValidatesArgumentsAndInitializesPool) {
    EXPECT_EQ(co::Pool<TestItem>::create(8, nullptr).value, co::Result::INVALID_ARGUMENT);

    co::Pool<TestItem> pool;
    EXPECT_EQ(co::Pool<TestItem>::create(0, &pool).value, co::Result::INVALID_ARGUMENT);
    EXPECT_EQ(pool.capacity(), 0u);

    const usize overflowCount = (std::numeric_limits<usize>::max() / sizeof(TestItem)) + 1;
    EXPECT_EQ(co::Pool<TestItem>::create(overflowCount, &pool).value, co::Result::OUT_OF_MEMORY);
    EXPECT_EQ(pool.capacity(), 0u);

    ASSERT_EQ(co::Pool<TestItem>::create(8, &pool).value, co::Result::SUCCESS);
    EXPECT_GE(pool.capacity(), 8u);
    EXPECT_EQ(pool.count(), 0u);
}

TEST(PoolTest, PushValidatesOutPtrAndZeroInitializes) {
    co::Pool<TestItem> pool;
    ASSERT_EQ(co::Pool<TestItem>::create(4, &pool).value, co::Result::SUCCESS);

    EXPECT_EQ(pool.push(nullptr).value, co::Result::INVALID_ARGUMENT);
    EXPECT_EQ(pool.count(), 0u);

    TestItem* a = nullptr;
    ASSERT_EQ(pool.push(&a).value, co::Result::SUCCESS);
    ASSERT_NE(a, nullptr);
    EXPECT_EQ(a->id, 0u);
    EXPECT_EQ(a->x, 0u);
    EXPECT_EQ(a->y, 0u);
    EXPECT_EQ(pool.count(), 1u);

    a->id = 123;
    a->x = 456;
    a->y = 789;

    ASSERT_EQ(pool.pop(a).value, co::Result::SUCCESS);
    EXPECT_EQ(pool.count(), 0u);

    TestItem* reused = nullptr;
    ASSERT_EQ(pool.push(&reused).value, co::Result::SUCCESS);
    EXPECT_EQ(reused, a);
    EXPECT_EQ(reused->id, 0u);
    EXPECT_EQ(reused->x, 0u);
    EXPECT_EQ(reused->y, 0u);
    EXPECT_EQ(pool.count(), 1u);
}

TEST(PoolTest, PushRespectsCapacityAndReturnsOutOfSpace) {
    co::Pool<TestItem> pool;
    ASSERT_EQ(co::Pool<TestItem>::create(1, &pool).value, co::Result::SUCCESS);
    const usize cap = pool.capacity();
    ASSERT_GT(cap, 0u);

    std::vector<TestItem*> items;
    items.reserve(cap);
    for (usize i = 0; i < cap; ++i) {
        TestItem* p = nullptr;
        ASSERT_EQ(pool.push(&p).value, co::Result::SUCCESS);
        p->id = i + 1;
        items.push_back(p);
    }

    EXPECT_EQ(pool.count(), cap);

    TestItem* extra = nullptr;
    EXPECT_EQ(pool.push(&extra).value, co::Result::OUT_OF_SPACE);
    EXPECT_EQ(extra, nullptr);
    EXPECT_EQ(pool.count(), cap);

    // Popping one item from a full pool frees a slot for reuse.
    TestItem* middle = items[cap / 2];
    ASSERT_EQ(pool.pop(middle).value, co::Result::SUCCESS);
    EXPECT_EQ(pool.count(), cap - 1);

    ASSERT_EQ(pool.push(&extra).value, co::Result::SUCCESS);
    EXPECT_EQ(extra, middle);
    EXPECT_EQ(pool.count(), cap);
}

TEST(PoolTest, PopHandlesFirstMiddleLastAndReusesInAddressOrder) {
    co::Pool<TestItem> pool;
    ASSERT_EQ(co::Pool<TestItem>::create(8, &pool).value, co::Result::SUCCESS);

    TestItem* p[5] = {};
    for (int i = 0; i < 5; ++i) {
        ASSERT_EQ(pool.push(&p[i]).value, co::Result::SUCCESS);
        p[i]->id = static_cast<co::u64>(i + 1);
    }
    EXPECT_EQ(pool.count(), 5u);

    // Pop middle, then tail, then head, then another middle.
    ASSERT_EQ(pool.pop(p[2]).value, co::Result::SUCCESS);
    ASSERT_EQ(pool.pop(p[4]).value, co::Result::SUCCESS);
    ASSERT_EQ(pool.pop(p[0]).value, co::Result::SUCCESS);
    ASSERT_EQ(pool.pop(p[3]).value, co::Result::SUCCESS);
    EXPECT_EQ(pool.count(), 1u);

    // Only p[1] should remain live.
    std::vector<co::u64> live;
    for (const auto& item : pool) {
        live.push_back(item.id);
    }
    ASSERT_EQ(live.size(), 1u);
    EXPECT_EQ(live[0], 2u);

    // Free list is kept sorted by address, so pushes reuse p[0], p[2], p[3], p[4].
    TestItem* r0 = nullptr;
    TestItem* r2 = nullptr;
    TestItem* r3 = nullptr;
    TestItem* r4 = nullptr;
    ASSERT_EQ(pool.push(&r0).value, co::Result::SUCCESS);
    ASSERT_EQ(pool.push(&r2).value, co::Result::SUCCESS);
    ASSERT_EQ(pool.push(&r3).value, co::Result::SUCCESS);
    ASSERT_EQ(pool.push(&r4).value, co::Result::SUCCESS);

    EXPECT_EQ(r0, p[0]);
    EXPECT_EQ(r2, p[2]);
    EXPECT_EQ(r3, p[3]);
    EXPECT_EQ(r4, p[4]);
    EXPECT_EQ(pool.count(), 5u);
}

TEST(PoolTest, PopRejectsOutOfBoundsMisalignedAndDoubleFree) {
    co::Pool<TestItem> pool;
    ASSERT_EQ(co::Pool<TestItem>::create(4, &pool).value, co::Result::SUCCESS);

    TestItem* a = nullptr;
    TestItem* b = nullptr;
    ASSERT_EQ(pool.push(&a).value, co::Result::SUCCESS);
    ASSERT_EQ(pool.push(&b).value, co::Result::SUCCESS);

    EXPECT_EQ(pool.pop(nullptr).value, co::Result::OUT_OF_BOUNDS);
    EXPECT_EQ(pool.pop(a - 1).value, co::Result::OUT_OF_BOUNDS);
    EXPECT_EQ(pool.pop(b + 1).value, co::Result::OUT_OF_BOUNDS);

    TestItem external{};
    EXPECT_EQ(pool.pop(&external).value, co::Result::OUT_OF_BOUNDS);

    auto* misaligned = reinterpret_cast<TestItem*>(reinterpret_cast<co::u8*>(a) + 1);
    EXPECT_NE(pool.pop(misaligned).value, co::Result::SUCCESS);
    EXPECT_EQ(pool.count(), 2u);

    // Double-free on head of free list.
    ASSERT_EQ(pool.pop(a).value, co::Result::SUCCESS);
    EXPECT_EQ(pool.count(), 1u);
    EXPECT_TRUE(pool.pop(a).error());
    EXPECT_EQ(pool.count(), 1u);

    // Double-free on tail of free list.
    ASSERT_EQ(pool.pop(b).value, co::Result::SUCCESS);
    EXPECT_EQ(pool.count(), 0u);
    EXPECT_TRUE(pool.pop(b).error());
    EXPECT_EQ(pool.count(), 0u);

    // Re-allocating after rejected double-frees still works cleanly.
    TestItem* r1 = nullptr;
    TestItem* r2 = nullptr;
    ASSERT_EQ(pool.push(&r1).value, co::Result::SUCCESS);
    ASSERT_EQ(pool.push(&r2).value, co::Result::SUCCESS);
    EXPECT_EQ(r1, a);
    EXPECT_EQ(r2, b);
    EXPECT_EQ(pool.count(), 2u);
}

TEST(PoolTest, SmallTypesSmallerThanPointerDoNotCorruptAdjacentSlots) {
    co::Pool<SmallItem> pool;
    ASSERT_EQ(co::Pool<SmallItem>::create(8, &pool).value, co::Result::SUCCESS);

    SmallItem* p[5] = {};
    for (int i = 0; i < 5; ++i) {
        ASSERT_EQ(pool.push(&p[i]).value, co::Result::SUCCESS);
        p[i]->value = static_cast<co::u32>(100 + i);
    }

    // Freeing p[1] and p[3] writes free-list pointers into those slots;
    // adjacent live items must remain untouched.
    ASSERT_EQ(pool.pop(p[1]).value, co::Result::SUCCESS);
    ASSERT_EQ(pool.pop(p[3]).value, co::Result::SUCCESS);

    EXPECT_EQ(p[0]->value, 100u);
    EXPECT_EQ(p[2]->value, 102u);
    EXPECT_EQ(p[4]->value, 104u);

    std::vector<co::u32> live;
    for (const auto& item : pool) {
        live.push_back(item.value);
    }
    ASSERT_EQ(live.size(), 3u);
    EXPECT_EQ(live[0], 100u);
    EXPECT_EQ(live[1], 102u);
    EXPECT_EQ(live[2], 104u);
}

TEST(PoolTest, IteratorPrefixPostfixAndSkipsFreeRanges) {
    co::Pool<TestItem> pool;
    ASSERT_EQ(co::Pool<TestItem>::create(8, &pool).value, co::Result::SUCCESS);

    TestItem* p[6] = {};
    for (int i = 0; i < 6; ++i) {
        ASSERT_EQ(pool.push(&p[i]).value, co::Result::SUCCESS);
        p[i]->id = static_cast<co::u64>(i);
    }

    // Create holes at beginning (0, 1), middle (3), and end (5).
    ASSERT_EQ(pool.pop(p[0]).value, co::Result::SUCCESS);
    ASSERT_EQ(pool.pop(p[1]).value, co::Result::SUCCESS);
    ASSERT_EQ(pool.pop(p[3]).value, co::Result::SUCCESS);
    ASSERT_EQ(pool.pop(p[5]).value, co::Result::SUCCESS);

    auto it = pool.begin();
    ASSERT_TRUE(it != pool.end());
    EXPECT_EQ(it->id, 2u);
    EXPECT_EQ((*it).id, 2u);

    // Postfix returns previous position, advances iterator.
    auto prev = it++;
    EXPECT_EQ(prev->id, 2u);
    EXPECT_EQ(it->id, 4u);

    // Prefix advances iterator and returns reference to self.
    auto& ref = ++it;
    EXPECT_EQ(&ref, &it);
    EXPECT_FALSE(it != pool.end());

    // Pop all elements and verify empty iteration.
    ASSERT_EQ(pool.pop(p[2]).value, co::Result::SUCCESS);
    ASSERT_EQ(pool.pop(p[4]).value, co::Result::SUCCESS);
    EXPECT_FALSE(pool.begin() != pool.end());
}

TEST(PoolTest, ConstIteratorPrefixPostfixAndSkipsFreeRanges) {
    co::Pool<TestItem> pool;
    ASSERT_EQ(co::Pool<TestItem>::create(8, &pool).value, co::Result::SUCCESS);

    TestItem* p[5] = {};
    for (int i = 0; i < 5; ++i) {
        ASSERT_EQ(pool.push(&p[i]).value, co::Result::SUCCESS);
        p[i]->id = static_cast<co::u64>(i * 10);
    }

    ASSERT_EQ(pool.pop(p[0]).value, co::Result::SUCCESS);
    ASSERT_EQ(pool.pop(p[2]).value, co::Result::SUCCESS);
    ASSERT_EQ(pool.pop(p[4]).value, co::Result::SUCCESS);

    const co::Pool<TestItem>& constPool = pool;
    EXPECT_EQ(constPool.count(), 2u);
    EXPECT_GE(constPool.capacity(), 8u);

    std::vector<co::u64> values;
    for (const auto& item : constPool) {
        values.push_back(item.id);
    }
    ASSERT_EQ(values.size(), 2u);
    EXPECT_EQ(values[0], 10u);
    EXPECT_EQ(values[1], 30u);

    auto cit = constPool.begin();
    ASSERT_TRUE(cit != constPool.end());
    EXPECT_EQ(cit->id, 10u);

    auto prev = cit++;
    EXPECT_EQ(prev->id, 10u);
    EXPECT_EQ((*cit).id, 30u);

    auto& ref = ++cit;
    EXPECT_EQ(&ref, &cit);
    EXPECT_FALSE(cit != constPool.end());
}

TEST(PoolTest, ConstructsAndDestroysNonTrivialObjects) {
    TrackedItem::reset();

    {
        co::Pool<TrackedItem> pool;
        ASSERT_EQ(co::Pool<TrackedItem>::create(4, &pool).value, co::Result::SUCCESS);

        TrackedItem* a = nullptr;
        TrackedItem* b = nullptr;
        TrackedItem* c = nullptr;
        ASSERT_EQ(pool.push(&a).value, co::Result::SUCCESS);
        ASSERT_EQ(pool.push(&b).value, co::Result::SUCCESS);
        ASSERT_EQ(pool.push(&c).value, co::Result::SUCCESS);

        EXPECT_EQ(TrackedItem::constructed, 3);
        EXPECT_EQ(TrackedItem::destroyed, 0);
        EXPECT_EQ(a->value, 42);
        EXPECT_EQ(b->value, 42);
        EXPECT_EQ(c->value, 42);

        ASSERT_EQ(pool.pop(b).value, co::Result::SUCCESS);
        EXPECT_EQ(TrackedItem::destroyed, 1);

        // Destroying the pool should destroy the remaining live items.
    }

    EXPECT_EQ(TrackedItem::constructed, 3);
    EXPECT_EQ(TrackedItem::destroyed, 3);
}

TEST(PoolTest, MoveConstructionAndAssignmentPreserveState) {
    co::Pool<TestItem> pool;
    ASSERT_EQ(co::Pool<TestItem>::create(4, &pool).value, co::Result::SUCCESS);

    TestItem* a = nullptr;
    TestItem* b = nullptr;
    ASSERT_EQ(pool.push(&a).value, co::Result::SUCCESS);
    ASSERT_EQ(pool.push(&b).value, co::Result::SUCCESS);
    a->id = 11;
    b->id = 22;
    ASSERT_EQ(pool.pop(a).value, co::Result::SUCCESS);

    co::Pool<TestItem> moved(std::move(pool));
    EXPECT_EQ(pool.count(), 0u);
    EXPECT_EQ(pool.capacity(), 0u);
    EXPECT_FALSE(pool.begin() != pool.end());

    EXPECT_EQ(moved.count(), 1u);
    auto it = moved.begin();
    ASSERT_TRUE(it != moved.end());
    EXPECT_EQ(it->id, 22u);

    co::Pool<TestItem> dest;
    dest = std::move(moved);
    EXPECT_EQ(moved.count(), 0u);
    EXPECT_EQ(moved.capacity(), 0u);
    EXPECT_FALSE(moved.begin() != moved.end());

    EXPECT_EQ(dest.count(), 1u);
    TestItem* reused = nullptr;
    ASSERT_EQ(dest.push(&reused).value, co::Result::SUCCESS);
    EXPECT_EQ(reused, a);
    EXPECT_EQ(dest.count(), 2u);
}

TEST(PoolTest, RecreatingPoolOverExistingPoolDestroysLiveObjects) {
    TrackedItem::reset();

    {
        co::Pool<TrackedItem> pool;
        ASSERT_EQ(co::Pool<TrackedItem>::create(4, &pool).value, co::Result::SUCCESS);

        TrackedItem* a = nullptr;
        TrackedItem* b = nullptr;
        ASSERT_EQ(pool.push(&a).value, co::Result::SUCCESS);
        ASSERT_EQ(pool.push(&b).value, co::Result::SUCCESS);
        EXPECT_EQ(TrackedItem::constructed, 2);
        EXPECT_EQ(TrackedItem::destroyed, 0);

        ASSERT_EQ(co::Pool<TrackedItem>::create(8, &pool).value, co::Result::SUCCESS);
        EXPECT_EQ(TrackedItem::destroyed, 2);
        EXPECT_EQ(pool.count(), 0u);
        EXPECT_GE(pool.capacity(), 8u);
    }

    EXPECT_EQ(TrackedItem::constructed, 2);
    EXPECT_EQ(TrackedItem::destroyed, 2);
}

TEST(PoolTest, GetReturnsLiveItemsAndNullForFreeOrOutOfRange) {
    co::Pool<TestItem> pool;
    ASSERT_EQ(co::Pool<TestItem>::create(4, &pool).value, co::Result::SUCCESS);

    const co::Pool<TestItem>* pPool = &pool;

    EXPECT_EQ(pool.get(0), nullptr);
    EXPECT_EQ(pool.get(100), nullptr);

    TestItem* a = nullptr;
    TestItem* b = nullptr;
    TestItem* c = nullptr;
    ASSERT_EQ(pool.push(&a).value, co::Result::SUCCESS);
    ASSERT_EQ(pool.push(&b).value, co::Result::SUCCESS);
    ASSERT_EQ(pool.push(&c).value, co::Result::SUCCESS);
    a->id = 10;
    b->id = 20;
    c->id = 30;

    EXPECT_EQ(pool.get(0), a);
    EXPECT_EQ(pool.get(1), b);
    EXPECT_EQ(pool.get(2), c);
    EXPECT_EQ(pool.get(3), nullptr);

    ASSERT_EQ(pool.pop(b).value, co::Result::SUCCESS);
    EXPECT_EQ(pool.get(0), a);
    EXPECT_EQ(pool.get(1), nullptr);
    EXPECT_EQ(pPool->get(2), c);

    TestItem* reused = nullptr;
    ASSERT_EQ(pool.push(&reused).value, co::Result::SUCCESS);
    EXPECT_EQ(reused, b);
    reused->id = 99;
    EXPECT_EQ(pool.get(1), reused);
    ASSERT_NE(pool.get(1), nullptr);
    EXPECT_EQ(pool.get(1)->id, 99u);
}

TEST(PoolTest, IndexOfValidatesPointersAndReturnsSlotIndex) {
    co::Pool<TestItem> pool;
    ASSERT_EQ(co::Pool<TestItem>::create(4, &pool).value, co::Result::SUCCESS);

    TestItem* a = nullptr;
    TestItem* b = nullptr;
    ASSERT_EQ(pool.push(&a).value, co::Result::SUCCESS);
    ASSERT_EQ(pool.push(&b).value, co::Result::SUCCESS);

    usize index = 123;
    EXPECT_EQ(pool.indexOf(nullptr, &index).value, co::Result::OUT_OF_BOUNDS);
    EXPECT_EQ(pool.indexOf(a, nullptr).value, co::Result::INVALID_ARGUMENT);

    TestItem external{};
    EXPECT_EQ(pool.indexOf(&external, &index).value, co::Result::OUT_OF_BOUNDS);
    EXPECT_EQ(pool.indexOf(a - 1, &index).value, co::Result::OUT_OF_BOUNDS);
    EXPECT_EQ(pool.indexOf(b + 1, &index).value, co::Result::OUT_OF_BOUNDS);

    auto* misaligned = reinterpret_cast<TestItem*>(reinterpret_cast<co::u8*>(a) + 1);
    EXPECT_EQ(pool.indexOf(misaligned, &index).value, co::Result::INVALID_ARGUMENT);

    ASSERT_EQ(pool.indexOf(a, &index).value, co::Result::SUCCESS);
    EXPECT_EQ(index, 0u);
    ASSERT_EQ(pool.indexOf(b, &index).value, co::Result::SUCCESS);
    EXPECT_EQ(index, 1u);

    ASSERT_EQ(pool.pop(a).value, co::Result::SUCCESS);
    usize freedIndex = 999;
    ASSERT_EQ(pool.indexOf(a, &freedIndex).value, co::Result::SUCCESS);
    EXPECT_EQ(freedIndex, 0u);
    EXPECT_EQ(pool.get(freedIndex), nullptr);
}

TEST(PoolTest, GetAndIndexOfWorkForSmallTypes) {
    co::Pool<SmallItem> pool;
    ASSERT_EQ(co::Pool<SmallItem>::create(8, &pool).value, co::Result::SUCCESS);

    SmallItem* p0 = nullptr;
    SmallItem* p1 = nullptr;
    SmallItem* p2 = nullptr;
    ASSERT_EQ(pool.push(&p0).value, co::Result::SUCCESS);
    ASSERT_EQ(pool.push(&p1).value, co::Result::SUCCESS);
    ASSERT_EQ(pool.push(&p2).value, co::Result::SUCCESS);
    p0->value = 7;
    p1->value = 8;
    p2->value = 9;

    EXPECT_EQ(pool.get(0), p0);
    EXPECT_EQ(pool.get(1), p1);
    EXPECT_EQ(pool.get(2), p2);
    EXPECT_EQ(pool.get(3), nullptr);

    usize i0 = 999;
    usize i1 = 999;
    usize i2 = 999;
    ASSERT_EQ(pool.indexOf(p0, &i0).value, co::Result::SUCCESS);
    ASSERT_EQ(pool.indexOf(p1, &i1).value, co::Result::SUCCESS);
    ASSERT_EQ(pool.indexOf(p2, &i2).value, co::Result::SUCCESS);
    EXPECT_EQ(i0, 0u);
    EXPECT_EQ(i1, 1u);
    EXPECT_EQ(i2, 2u);

    ASSERT_EQ(pool.pop(p1).value, co::Result::SUCCESS);
    EXPECT_EQ(pool.get(1), nullptr);

    usize freedIndex = 999;
    ASSERT_EQ(pool.indexOf(p1, &freedIndex).value, co::Result::SUCCESS);
    EXPECT_EQ(freedIndex, 1u);
}

TEST(PoolTest, GetAndIndexOfOnDefaultConstructedPool) {
    co::Pool<TestItem> pool;

    EXPECT_EQ(pool.get(0), nullptr);
    EXPECT_EQ(pool.get(1), nullptr);

    usize index = 77;
    TestItem stackItem{};
    EXPECT_EQ(pool.indexOf(nullptr, &index).value, co::Result::OUT_OF_BOUNDS);
    EXPECT_EQ(pool.indexOf(&stackItem, &index).value, co::Result::OUT_OF_BOUNDS);
    EXPECT_EQ(pool.indexOf(&stackItem, nullptr).value, co::Result::INVALID_ARGUMENT);
}
