#include <gtest/gtest.h>

#include <Cobalt/Platform/Allocator.hpp>
#include <Cobalt/Core/Span.hpp>

#include <cstring>
#include <limits>
#include <utility>

namespace {

struct TestRecord {
    co::u64 a;
    co::u32 b;
    co::u32 c;
};

} // namespace

TEST(InPlaceAllocatorTest, RawBufferConstructionAndBasicMetadata) {
    co::u8 buffer[64] = {};
    co::InPlaceAllocator inPlace(buffer, sizeof(buffer));
    co::LinearAllocator alloc = inPlace;

    EXPECT_EQ(alloc.impl(), &inPlace);
    EXPECT_EQ(alloc.capacity(), sizeof(buffer));
    EXPECT_EQ(alloc.index(), 0u);
    EXPECT_EQ(alloc.get(0), buffer);
}

TEST(InPlaceAllocatorTest, SpanConstructorUsesByteSize) {
    co::u32 buffer[8] = {};
    co::InPlaceAllocator inPlace(co::Span<co::u32>(buffer, 8));
    co::LinearAllocator alloc = inPlace.asAllocator();

    EXPECT_EQ(alloc.capacity(), sizeof(buffer));
    EXPECT_EQ(alloc.index(), 0u);
}

TEST(InPlaceAllocatorTest, PushZeroesMemoryAndAdvancesIndex) {
    co::u8 buffer[64];
    std::memset(buffer, 0xAB, sizeof(buffer));

    co::InPlaceAllocator inPlace(buffer, sizeof(buffer));
    co::LinearAllocator alloc = inPlace;

    void* first = nullptr;
    EXPECT_EQ(alloc.push(&first, 16).value, co::Result::SUCCESS);
    EXPECT_EQ(first, buffer);
    EXPECT_EQ(alloc.index(), 16u);
    for (usize i = 0; i < 16; ++i) {
        EXPECT_EQ(buffer[i], 0u);
    }

    std::memset(first, 0xFF, 16);

    void* second = nullptr;
    EXPECT_EQ(alloc.push(&second, 12).value, co::Result::SUCCESS);
    EXPECT_EQ(second, buffer + 16);
    EXPECT_EQ(alloc.index(), 28u);

    EXPECT_EQ(alloc.get(0), buffer);
    EXPECT_EQ(alloc.get(16), buffer + 16);
    EXPECT_EQ(alloc.get(27), buffer + 27);
    EXPECT_EQ(alloc.get(28), buffer + 28);

    // Popping and re-pushing must zero the reused region.
    EXPECT_EQ(alloc.clear().value, co::Result::SUCCESS);
    void* reused = nullptr;
    EXPECT_EQ(alloc.push(&reused, 16).value, co::Result::SUCCESS);
    EXPECT_EQ(reused, buffer);
    for (usize i = 0; i < 16; ++i) {
        EXPECT_EQ(static_cast<co::u8*>(reused)[i], 0u);
    }
}

TEST(InPlaceAllocatorTest, PushEdgeCases) {
    co::u8 buffer[16] = {};
    co::InPlaceAllocator inPlace(buffer, sizeof(buffer));
    co::LinearAllocator alloc = inPlace;

    void* ptr = reinterpret_cast<void*>(0x1234);
    EXPECT_EQ(alloc.push(&ptr, 0).value, co::Result::NO_CHANGE);
    EXPECT_EQ(ptr, reinterpret_cast<void*>(0x1234));
    EXPECT_EQ(alloc.index(), 0u);

    EXPECT_EQ(alloc.push(nullptr, 4).value, co::Result::INVALID_ARGUMENT);
    EXPECT_EQ(alloc.index(), 0u);

    EXPECT_EQ(alloc.push(&ptr, 17).value, co::Result::OUT_OF_MEMORY);
    EXPECT_EQ(alloc.index(), 0u);

    EXPECT_EQ(alloc.push(&ptr, 16).value, co::Result::SUCCESS);
    EXPECT_EQ(alloc.index(), 16u);
    EXPECT_EQ(alloc.push(&ptr, 1).value, co::Result::OUT_OF_MEMORY);
    EXPECT_EQ(alloc.index(), 16u);
}

TEST(InPlaceAllocatorTest, PopPopToPopToPtrAndClear) {
    co::u8 buffer[64] = {};
    co::InPlaceAllocator inPlace(buffer, sizeof(buffer));
    co::LinearAllocator alloc = inPlace;

    EXPECT_EQ(alloc.pop(0).value, co::Result::NO_CHANGE);
    EXPECT_EQ(alloc.pop(1).value, co::Result::OUT_OF_BOUNDS);
    EXPECT_EQ(alloc.clear().value, co::Result::NO_CHANGE);
    EXPECT_EQ(alloc.popToPtr(buffer).value, co::Result::NO_CHANGE);

    void* ptr = nullptr;
    ASSERT_EQ(alloc.push(&ptr, 32).value, co::Result::SUCCESS);

    EXPECT_EQ(alloc.popTo(32).value, co::Result::NO_CHANGE);
    EXPECT_EQ(alloc.popTo(33).value, co::Result::OUT_OF_BOUNDS);
    EXPECT_EQ(alloc.pop(33).value, co::Result::OUT_OF_BOUNDS);

    EXPECT_EQ(alloc.pop(8).value, co::Result::SUCCESS);
    EXPECT_EQ(alloc.index(), 24u);

    EXPECT_EQ(alloc.popToPtr(buffer - 1).value, co::Result::OUT_OF_BOUNDS);
    EXPECT_EQ(alloc.popToPtr(buffer + 25).value, co::Result::OUT_OF_BOUNDS);
    EXPECT_EQ(alloc.popToPtr(buffer + 24).value, co::Result::NO_CHANGE);
    EXPECT_EQ(alloc.popToPtr(buffer + 10).value, co::Result::SUCCESS);
    EXPECT_EQ(alloc.index(), 10u);

    EXPECT_EQ(alloc.popTo(4).value, co::Result::SUCCESS);
    EXPECT_EQ(alloc.index(), 4u);

    EXPECT_EQ(alloc.clear().value, co::Result::SUCCESS);
    EXPECT_EQ(alloc.index(), 0u);
    EXPECT_EQ(alloc.get(0), buffer);
}

TEST(InPlaceAllocatorTest, MoveConstructionAndAssignment) {
    co::u8 bufferA[32] = {};
    co::u8 bufferB[16] = {};

    co::InPlaceAllocator a(bufferA, sizeof(bufferA));
    void* ptr = nullptr;
    ASSERT_EQ(a.asAllocator().push(&ptr, 8).value, co::Result::SUCCESS);

    co::InPlaceAllocator moved(std::move(a));
    EXPECT_EQ(a.asAllocator().capacity(), 0u);
    EXPECT_EQ(a.asAllocator().index(), 0u);
    EXPECT_EQ(moved.asAllocator().capacity(), sizeof(bufferA));
    EXPECT_EQ(moved.asAllocator().index(), 8u);
    EXPECT_EQ(moved.asAllocator().get(0), bufferA);

    co::InPlaceAllocator b(bufferB, sizeof(bufferB));
    b = std::move(moved);
    EXPECT_EQ(moved.asAllocator().capacity(), 0u);
    EXPECT_EQ(moved.asAllocator().index(), 0u);
    EXPECT_EQ(b.asAllocator().capacity(), sizeof(bufferA));
    EXPECT_EQ(b.asAllocator().index(), 8u);
    EXPECT_EQ(b.asAllocator().get(0), bufferA);
}

TEST(LinearAllocatorTest, AllocateTypedAndEdgeCases) {
    co::u8 buffer[64] = {};
    co::InPlaceAllocator inPlace(buffer, sizeof(buffer));
    co::LinearAllocator alloc = inPlace;

    TestRecord* single = nullptr;
    ASSERT_EQ(alloc.allocate(&single).value, co::Result::SUCCESS);
    ASSERT_NE(single, nullptr);
    EXPECT_EQ(single->a, 0u);
    EXPECT_EQ(single->b, 0u);
    EXPECT_EQ(single->c, 0u);
    EXPECT_EQ(alloc.index(), sizeof(TestRecord));

    TestRecord* arr = nullptr;
    ASSERT_EQ(alloc.allocate(&arr, 2).value, co::Result::SUCCESS);
    EXPECT_EQ(arr, single + 1);
    EXPECT_EQ(alloc.index(), 3u * sizeof(TestRecord));

    TestRecord* sentinel = reinterpret_cast<TestRecord*>(0x1234);
    EXPECT_EQ(alloc.allocate(&sentinel, 0).value, co::Result::NO_CHANGE);
    EXPECT_EQ(sentinel, reinterpret_cast<TestRecord*>(0x1234));

    EXPECT_EQ(alloc.allocate<TestRecord>(nullptr, 1).value, co::Result::INVALID_ARGUMENT);

    const usize overflowCount = (std::numeric_limits<usize>::max() / sizeof(TestRecord)) + 1;
    EXPECT_EQ(alloc.allocate(&arr, overflowCount).value, co::Result::OUT_OF_MEMORY);

    EXPECT_EQ(alloc.allocate(&arr, 2).value, co::Result::OUT_OF_MEMORY);
}

TEST(LinearAllocatorTest, CopyAndMovePreserveHandle) {
    co::u8 buffer[32] = {};
    co::InPlaceAllocator inPlace(buffer, sizeof(buffer));
    co::LinearAllocator original = inPlace;
    co::LinearAllocator copied(original);

    void* ptr = nullptr;
    ASSERT_EQ(copied.push(&ptr, 8).value, co::Result::SUCCESS);
    EXPECT_EQ(original.index(), 8u);
    EXPECT_EQ(copied.get(0), original.get(0));

    co::LinearAllocator moved(std::move(copied));
    EXPECT_EQ(moved.index(), 8u);
    EXPECT_EQ(moved.capacity(), sizeof(buffer));
}

TEST(AllocationFrameTest, ScopedRollbackAndRelativeAddressing) {
    co::u8 buffer[128] = {};
    co::InPlaceAllocator inPlace(buffer, sizeof(buffer));
    co::LinearAllocator root = inPlace;

    void* rootPtr = nullptr;
    ASSERT_EQ(root.push(&rootPtr, 16).value, co::Result::SUCCESS);
    EXPECT_EQ(root.index(), 16u);

    {
        co::AllocationFrame frame(root);
        co::LinearAllocator frameAlloc = frame;

        EXPECT_EQ(frameAlloc.index(), 0u);
        EXPECT_EQ(frameAlloc.capacity(), 112u);
        EXPECT_EQ(frameAlloc.get(0), buffer + 16);

        void* framePtr = nullptr;
        EXPECT_EQ(frameAlloc.push(&framePtr, 0).value, co::Result::NO_CHANGE);
        EXPECT_EQ(frameAlloc.pop(0).value, co::Result::NO_CHANGE);

        ASSERT_EQ(frameAlloc.push(&framePtr, 24).value, co::Result::SUCCESS);
        EXPECT_EQ(framePtr, buffer + 16);
        EXPECT_EQ(frameAlloc.index(), 24u);
        EXPECT_EQ(frameAlloc.get(0), buffer + 16);
        EXPECT_EQ(frameAlloc.get(23), buffer + 39);
        EXPECT_EQ(frameAlloc.get(24), buffer + 40);

        // Cannot pop past the start of the frame.
        EXPECT_EQ(frameAlloc.pop(25).value, co::Result::OUT_OF_BOUNDS);
        EXPECT_EQ(frameAlloc.index(), 24u);
        EXPECT_EQ(root.index(), 40u);

        EXPECT_EQ(frameAlloc.pop(8).value, co::Result::SUCCESS);
        EXPECT_EQ(frameAlloc.index(), 16u);
        EXPECT_EQ(root.index(), 32u);
    }

    EXPECT_EQ(root.index(), 16u);
    EXPECT_EQ(root.get(0), rootPtr);
}

TEST(AllocationFrameTest, NestedFramesRollbackInOrder) {
    co::u8 buffer[128] = {};
    co::InPlaceAllocator inPlace(buffer, sizeof(buffer));
    co::LinearAllocator root = inPlace;

    {
        co::AllocationFrame outer(root);
        co::LinearAllocator outerAlloc = outer;
        void* p1 = nullptr;
        ASSERT_EQ(outerAlloc.push(&p1, 16).value, co::Result::SUCCESS);

        {
            co::AllocationFrame inner(outerAlloc);
            co::LinearAllocator innerAlloc = inner;
            void* p2 = nullptr;
            ASSERT_EQ(innerAlloc.push(&p2, 32).value, co::Result::SUCCESS);
            EXPECT_EQ(p2, buffer + 16);
            EXPECT_EQ(innerAlloc.index(), 32u);
            EXPECT_EQ(outerAlloc.index(), 48u);
            EXPECT_EQ(root.index(), 48u);
        }

        EXPECT_EQ(outerAlloc.index(), 16u);
        EXPECT_EQ(root.index(), 16u);
    }

    EXPECT_EQ(root.index(), 0u);
}

TEST(AllocationFrameTest, MoveTransfersOwnershipAndCleansUpPreviousFrame) {
    co::u8 buffer[128] = {};
    co::InPlaceAllocator inPlace(buffer, sizeof(buffer));
    co::LinearAllocator root = inPlace;

    void* ptr = nullptr;
    ASSERT_EQ(root.push(&ptr, 8).value, co::Result::SUCCESS);

    co::AllocationFrame first(root);
    ASSERT_EQ(first.asAllocator().push(&ptr, 16).value, co::Result::SUCCESS);
    EXPECT_EQ(root.index(), 24u);

    co::AllocationFrame moved(std::move(first));
    EXPECT_EQ(root.index(), 24u);

    {
        co::AllocationFrame second(root);
        ASSERT_EQ(second.asAllocator().push(&ptr, 12).value, co::Result::SUCCESS);
        EXPECT_EQ(root.index(), 36u);

        // Moving moved (outer, starting at 8) into second (inner, starting at 24)
        // rolls back second to 24 and transfers outer ownership into second.
        second = std::move(moved);
        EXPECT_EQ(root.index(), 24u);
    }

    // Leaving scope rolls back the transferred outer frame to 8.
    EXPECT_EQ(root.index(), 8u);
}

TEST(ArenaTest, DefaultConstructedIsUninitialized) {
    co::Arena arena;
    co::LinearAllocator alloc = arena;

    EXPECT_EQ(alloc.capacity(), 0u);
    EXPECT_EQ(alloc.index(), 0u);
    EXPECT_EQ(alloc.get(0), nullptr);

    void* ptr = nullptr;
    EXPECT_EQ(alloc.push(&ptr, 16).value, co::Result::UNINITIALIZED);
    EXPECT_EQ(alloc.pop(16).value, co::Result::UNINITIALIZED);
}

TEST(ArenaTest, CreateValidatesArgumentsAndAlignsCapacity) {
    co::Arena arena;

    EXPECT_EQ(co::Arena::create(1024, nullptr).value, co::Result::INVALID_ARGUMENT);
    EXPECT_EQ(co::Arena::create(0, &arena).value, co::Result::INVALID_ARGUMENT);
    EXPECT_EQ(co::Arena::create(std::numeric_limits<usize>::max(), &arena).value,
              co::Result::OUT_OF_MEMORY);

    ASSERT_EQ(co::Arena::create(1, &arena).value, co::Result::SUCCESS);
    co::LinearAllocator alloc = arena;

    EXPECT_GE(alloc.capacity(), 1u);
    EXPECT_EQ(alloc.index(), 0u);
}

TEST(ArenaTest, PushPopAcrossPagesAndDecommitRecommit) {
    co::Arena arena;
    ASSERT_EQ(co::Arena::create(1, &arena).value, co::Result::SUCCESS);
    const usize page = arena.asAllocator().capacity();
    ASSERT_GT(page, 0u);

    const usize totalCapacity = page * 4;
    ASSERT_EQ(co::Arena::create(totalCapacity, &arena).value, co::Result::SUCCESS);
    co::LinearAllocator alloc = arena;
    EXPECT_EQ(alloc.capacity(), totalCapacity);

    void* p0 = nullptr;
    EXPECT_EQ(alloc.push(&p0, 0).value, co::Result::NO_CHANGE);
    EXPECT_EQ(alloc.push(nullptr, 16).value, co::Result::INVALID_ARGUMENT);
    EXPECT_EQ(alloc.pop(0).value, co::Result::NO_CHANGE);
    EXPECT_EQ(alloc.pop(1).value, co::Result::OUT_OF_BOUNDS);

    // First page commit.
    ASSERT_EQ(alloc.push(&p0, 64).value, co::Result::SUCCESS);
    ASSERT_NE(p0, nullptr);
    std::memset(p0, 0x5A, 64);
    EXPECT_EQ(alloc.index(), 64u);
    EXPECT_EQ(alloc.get(0), p0);

    // Push past two more pages.
    void* p1 = nullptr;
    const usize crossSize = page * 2 + 128;
    ASSERT_EQ(alloc.push(&p1, crossSize).value, co::Result::SUCCESS);
    EXPECT_EQ(p1, static_cast<co::u8*>(p0) + 64);
    std::memset(p1, 0xC3, crossSize);
    EXPECT_EQ(alloc.index(), 64u + crossSize);

    // Cannot exceed reserved capacity.
    void* overflow = nullptr;
    EXPECT_EQ(alloc.push(&overflow, totalCapacity).value, co::Result::OUT_OF_MEMORY);

    // Pop back within page 0 (decommits upper pages).
    ASSERT_EQ(alloc.popTo(64).value, co::Result::SUCCESS);
    EXPECT_EQ(alloc.index(), 64u);
    for (usize i = 0; i < 64; ++i) {
        EXPECT_EQ(static_cast<co::u8*>(p0)[i], 0x5Au);
    }

    // Re-committing upper pages returns zeroed memory.
    void* p2 = nullptr;
    ASSERT_EQ(alloc.push(&p2, crossSize).value, co::Result::SUCCESS);
    EXPECT_EQ(p2, p1);
    for (usize i = 0; i < crossSize; ++i) {
        EXPECT_EQ(static_cast<co::u8*>(p2)[i], 0u);
    }

    // Pop back to 0 and push again.
    ASSERT_EQ(alloc.clear().value, co::Result::SUCCESS);
    EXPECT_EQ(alloc.index(), 0u);

    void* p3 = nullptr;
    ASSERT_EQ(alloc.push(&p3, 64).value, co::Result::SUCCESS);
    EXPECT_EQ(p3, p0);
    for (usize i = 0; i < 64; ++i) {
        EXPECT_EQ(static_cast<co::u8*>(p3)[i], 0u);
    }
}

TEST(ArenaTest, PopToPtrAndTypedAllocate) {
    co::Arena arena;
    ASSERT_EQ(co::Arena::create(4096, &arena).value, co::Result::SUCCESS);
    co::LinearAllocator alloc = arena;

    TestRecord* records = nullptr;
    ASSERT_EQ(alloc.allocate(&records, 4).value, co::Result::SUCCESS);
    ASSERT_NE(records, nullptr);
    records[0] = { 1, 2, 3 };
    records[1] = { 4, 5, 6 };

    EXPECT_EQ(alloc.popToPtr(records + 2).value, co::Result::SUCCESS);
    EXPECT_EQ(alloc.index(), 2u * sizeof(TestRecord));
    EXPECT_EQ(records[1].a, 4u);
    EXPECT_EQ(alloc.popToPtr(records + 3).value, co::Result::OUT_OF_BOUNDS);
    EXPECT_EQ(alloc.popToPtr(records - 1).value, co::Result::OUT_OF_BOUNDS);
}

TEST(ArenaTest, MoveConstructionAndAssignment) {
    co::Arena a;
    ASSERT_EQ(co::Arena::create(4096, &a).value, co::Result::SUCCESS);
    void* ptrA = nullptr;
    ASSERT_EQ(a.asAllocator().push(&ptrA, 32).value, co::Result::SUCCESS);
    const usize capA = a.asAllocator().capacity();

    co::Arena moved(std::move(a));
    EXPECT_EQ(a.asAllocator().capacity(), 0u);
    EXPECT_EQ(a.asAllocator().index(), 0u);
    EXPECT_EQ(moved.asAllocator().capacity(), capA);
    EXPECT_EQ(moved.asAllocator().index(), 32u);
    EXPECT_EQ(moved.asAllocator().get(0), ptrA);

    co::Arena b;
    ASSERT_EQ(co::Arena::create(8192, &b).value, co::Result::SUCCESS);
    b = std::move(moved);
    EXPECT_EQ(moved.asAllocator().capacity(), 0u);
    EXPECT_EQ(moved.asAllocator().index(), 0u);
    EXPECT_EQ(b.asAllocator().capacity(), capA);
    EXPECT_EQ(b.asAllocator().index(), 32u);
    EXPECT_EQ(b.asAllocator().get(0), ptrA);
}

TEST(ArenaTest, WorksWithAllocationFrame) {
    co::Arena arena;
    ASSERT_EQ(co::Arena::create(16384, &arena).value, co::Result::SUCCESS);
    co::LinearAllocator root = arena;

    void* base = nullptr;
    ASSERT_EQ(root.push(&base, 64).value, co::Result::SUCCESS);
    std::memset(base, 0x11, 64);

    {
        co::AllocationFrame frame(root);
        void* temp = nullptr;
        ASSERT_EQ(frame.asAllocator().push(&temp, 8192).value, co::Result::SUCCESS);
        std::memset(temp, 0x22, 8192);
        EXPECT_EQ(frame.asAllocator().index(), 8192u);
    }

    EXPECT_EQ(root.index(), 64u);
    for (usize i = 0; i < 64; ++i) {
        EXPECT_EQ(static_cast<co::u8*>(base)[i], 0x11u);
    }
}
