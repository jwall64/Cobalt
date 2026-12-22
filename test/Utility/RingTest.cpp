#include <gtest/gtest.h>

#include <Cobalt/Utility/Ring.hpp>

#include <cstring>
#include <string>
#include <vector>

namespace {

struct TrackedRingItem {
    static inline int constructed = 0;
    static inline int copied = 0;
    static inline int moved = 0;
    static inline int destroyed = 0;

    int value;

    explicit TrackedRingItem(int v = 0) : value(v) { ++constructed; }
    TrackedRingItem(const TrackedRingItem& other) : value(other.value) { ++copied; }
    TrackedRingItem(TrackedRingItem&& other) noexcept : value(other.value) {
        other.value = -1;
        ++moved;
    }
    TrackedRingItem& operator=(const TrackedRingItem& other) = default;
    TrackedRingItem& operator=(TrackedRingItem&& other) noexcept {
        value = other.value;
        other.value = -1;
        return *this;
    }
    ~TrackedRingItem() { ++destroyed; }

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

} // namespace

TEST(RingBufferTest, CreateValidatesArguments) {
    co::u8 storage[8] = {};
    co::RingBuffer rb;

    EXPECT_EQ(co::RingBuffer::create(storage, 8, nullptr).value, co::Result::INVALID_ARGUMENT);
    EXPECT_EQ(co::RingBuffer::create(nullptr, 8, &rb).value, co::Result::INVALID_ARGUMENT);
    EXPECT_EQ(co::RingBuffer::create(storage, 0, &rb).value, co::Result::INVALID_ARGUMENT);

    ASSERT_EQ(co::RingBuffer::create(storage, 8, &rb).value, co::Result::SUCCESS);
}

TEST(RingBufferTest, WritePeekReadBasic) {
    co::u8 storage[8] = {};
    co::RingBuffer rb;
    ASSERT_EQ(co::RingBuffer::create(storage, sizeof(storage), &rb).value, co::Result::SUCCESS);

    const char input[] = "hello";
    usize written = 0;
    ASSERT_EQ(rb.write(input, 5, &written).value, co::Result::SUCCESS);
    EXPECT_EQ(written, 5u);

    char out[8] = {};
    usize readCount = 0;
    ASSERT_EQ(rb.peek(out, 5, &readCount).value, co::Result::SUCCESS);
    EXPECT_EQ(readCount, 5u);
    EXPECT_EQ(std::string(out, readCount), "hello");

    std::memset(out, 0, sizeof(out));
    ASSERT_EQ(rb.read(out, 3, &readCount).value, co::Result::SUCCESS);
    EXPECT_EQ(readCount, 3u);
    EXPECT_EQ(std::string(out, readCount), "hel");

    std::memset(out, 0, sizeof(out));
    ASSERT_EQ(rb.read(out, sizeof(out), &readCount).value, co::Result::SUCCESS);
    EXPECT_EQ(readCount, 2u);
    EXPECT_EQ(std::string(out, readCount), "lo");

    // Buffer is now empty.
    ASSERT_EQ(rb.read(out, sizeof(out), &readCount).value, co::Result::SUCCESS);
    EXPECT_EQ(readCount, 0u);
}

TEST(RingBufferTest, WrapAroundWriteAndReadWhenReaderAheadOfWriter) {
    co::u8 storage[8] = {};
    co::RingBuffer rb;
    ASSERT_EQ(co::RingBuffer::create(storage, sizeof(storage), &rb).value, co::Result::SUCCESS);

    usize written = 0;
    usize readCount = 0;
    char out[16] = {};

    // Write 6, read 4 -> reader at 4, writer at 6.
    ASSERT_EQ(rb.write("123456", 6, &written).value, co::Result::SUCCESS);
    EXPECT_EQ(written, 6u);
    ASSERT_EQ(rb.read(out, 4, &readCount).value, co::Result::SUCCESS);
    EXPECT_EQ(readCount, 4u);
    EXPECT_EQ(std::string(out, readCount), "1234");

    // Write 4 more ("abcd") -> wraps around: "ab" at [6..8), "cd" at [0..2).
    // Now writer (2) < reader (4).
    ASSERT_EQ(rb.write("abcd", 4, &written).value, co::Result::SUCCESS);
    EXPECT_EQ(written, 4u);

    // Write 2 more ("XY") while reader (4) > writer (2).
    ASSERT_EQ(rb.write("XY", 2, &written).value, co::Result::SUCCESS);
    EXPECT_EQ(written, 2u);

    // Buffer is now completely full (8 bytes: "56abcdXY").
    ASSERT_EQ(rb.write("ZZ", 2, &written).value, co::Result::SUCCESS);
    EXPECT_EQ(written, 0u);

    std::memset(out, 0, sizeof(out));
    ASSERT_EQ(rb.peek(out, sizeof(out), &readCount).value, co::Result::SUCCESS);
    EXPECT_EQ(readCount, 8u);
    EXPECT_EQ(std::string(out, readCount), "56abcdXY");

    std::memset(out, 0, sizeof(out));
    ASSERT_EQ(rb.read(out, sizeof(out), &readCount).value, co::Result::SUCCESS);
    EXPECT_EQ(readCount, 8u);
    EXPECT_EQ(std::string(out, readCount), "56abcdXY");
}

TEST(RingBufferTest, FillToExactCapacityAndReadBack) {
    co::u8 storage[8] = {};
    co::RingBuffer rb;
    ASSERT_EQ(co::RingBuffer::create(storage, sizeof(storage), &rb).value, co::Result::SUCCESS);

    usize written = 0;
    usize readCount = 0;
    char out[16] = {};

    ASSERT_EQ(rb.write("ABCDEFGH", 8, &written).value, co::Result::SUCCESS);
    EXPECT_EQ(written, 8u);

    // Full buffer rejects additional bytes.
    ASSERT_EQ(rb.write("Z", 1, &written).value, co::Result::SUCCESS);
    EXPECT_EQ(written, 0u);

    ASSERT_EQ(rb.read(out, 3, &readCount).value, co::Result::SUCCESS);
    EXPECT_EQ(readCount, 3u);
    EXPECT_EQ(std::string(out, readCount), "ABC");

    // Fill the 3 freed bytes to reach full capacity again with reader == writer.
    ASSERT_EQ(rb.write("123", 3, &written).value, co::Result::SUCCESS);
    EXPECT_EQ(written, 3u);

    ASSERT_EQ(rb.read(out, sizeof(out), &readCount).value, co::Result::SUCCESS);
    EXPECT_EQ(readCount, 8u);
    EXPECT_EQ(std::string(out, readCount), "DEFGH123");
}

TEST(RingBufferTest, OverwriteOnEmptyPartialFullAndOversized) {
    co::u8 storage[8] = {};
    co::RingBuffer rb;
    ASSERT_EQ(co::RingBuffer::create(storage, sizeof(storage), &rb).value, co::Result::SUCCESS);

    char out[16] = {};
    usize readCount = 0;

    // Overwrite on empty buffer behaves like a normal write.
    ASSERT_EQ(rb.overwrite("ABC", 3).value, co::Result::SUCCESS);
    ASSERT_EQ(rb.read(out, sizeof(out), &readCount).value, co::Result::SUCCESS);
    EXPECT_EQ(readCount, 3u);
    EXPECT_EQ(std::string(out, readCount), "ABC");

    // Overwrite on partially filled buffer evicts only what overflows.
    usize written = 0;
    ASSERT_EQ(rb.write("ABCDEF", 6, &written).value, co::Result::SUCCESS);
    ASSERT_EQ(rb.overwrite("XYZ", 3).value, co::Result::SUCCESS);
    ASSERT_EQ(rb.read(out, sizeof(out), &readCount).value, co::Result::SUCCESS);
    EXPECT_EQ(readCount, 8u);
    EXPECT_EQ(std::string(out, readCount), "BCDEFXYZ");

    // Overwrite on full buffer evicts oldest bytes.
    ASSERT_EQ(rb.write("ABCDEFGH", 8, &written).value, co::Result::SUCCESS);
    ASSERT_EQ(rb.overwrite("12", 2).value, co::Result::SUCCESS);
    ASSERT_EQ(rb.read(out, sizeof(out), &readCount).value, co::Result::SUCCESS);
    EXPECT_EQ(readCount, 8u);
    EXPECT_EQ(std::string(out, readCount), "CDEFGH12");

    // Overwrite with more than capacity keeps the last `length` bytes.
    ASSERT_EQ(rb.overwrite("0123456789AB", 12).value, co::Result::SUCCESS);
    ASSERT_EQ(rb.read(out, sizeof(out), &readCount).value, co::Result::SUCCESS);
    EXPECT_EQ(readCount, 8u);
    EXPECT_EQ(std::string(out, readCount), "456789AB");
}

TEST(RingBufferTest, RewindRestoresReaderToStart) {
    co::u8 storage[8] = {};
    co::RingBuffer rb;
    ASSERT_EQ(co::RingBuffer::create(storage, sizeof(storage), &rb).value, co::Result::SUCCESS);

    usize written = 0;
    usize readCount = 0;
    char out[16] = {};

    ASSERT_EQ(rb.write("hello", 5, &written).value, co::Result::SUCCESS);
    ASSERT_EQ(rb.read(out, 5, &readCount).value, co::Result::SUCCESS);
    EXPECT_EQ(readCount, 5u);
    EXPECT_EQ(std::string(out, readCount), "hello");

    rb.rewind();
    std::memset(out, 0, sizeof(out));
    ASSERT_EQ(rb.read(out, sizeof(out), &readCount).value, co::Result::SUCCESS);
    EXPECT_EQ(readCount, 5u);
    EXPECT_EQ(std::string(out, readCount), "hello");
}

TEST(RingTest, PushPeekPopWithoutOverwrite) {
    co::Ring<int, 3> ring;
    ring.bOverwrite = false;

    const int* peeked = nullptr;
    EXPECT_EQ(ring.peek(&peeked).value, co::Result::NOT_FOUND);

    int out = 0;
    EXPECT_EQ(ring.pop(&out).value, co::Result::NOT_FOUND);

    ASSERT_EQ(ring.push(10).value, co::Result::SUCCESS);
    ASSERT_EQ(ring.push(20).value, co::Result::SUCCESS);
    ASSERT_EQ(ring.emplace(30).value, co::Result::SUCCESS);
    EXPECT_EQ(ring.push(40).value, co::Result::OUT_OF_SPACE);

    ASSERT_EQ(ring.peek(&peeked).value, co::Result::SUCCESS);
    ASSERT_NE(peeked, nullptr);
    EXPECT_EQ(*peeked, 10);

    ASSERT_EQ(ring.pop(&out).value, co::Result::SUCCESS);
    EXPECT_EQ(out, 10);
    ASSERT_EQ(ring.pop(&out).value, co::Result::SUCCESS);
    EXPECT_EQ(out, 20);
    ASSERT_EQ(ring.pop(&out).value, co::Result::SUCCESS);
    EXPECT_EQ(out, 30);

    EXPECT_EQ(ring.peek(&peeked).value, co::Result::NOT_FOUND);
    EXPECT_EQ(ring.pop(&out).value, co::Result::NOT_FOUND);
}

TEST(RingTest, PushWrapAroundAndOverwrite) {
    co::Ring<int, 3> ring;
    ring.bOverwrite = true;

    ASSERT_EQ(ring.push(1).value, co::Result::SUCCESS);
    ASSERT_EQ(ring.push(2).value, co::Result::SUCCESS);
    ASSERT_EQ(ring.push(3).value, co::Result::SUCCESS);
    ASSERT_EQ(ring.push(4).value, co::Result::SUCCESS);
    ASSERT_EQ(ring.push(5).value, co::Result::SUCCESS);

    int out = 0;
    ASSERT_EQ(ring.pop(&out).value, co::Result::SUCCESS);
    EXPECT_EQ(out, 3);
    ASSERT_EQ(ring.pop(&out).value, co::Result::SUCCESS);
    EXPECT_EQ(out, 4);
    ASSERT_EQ(ring.pop(&out).value, co::Result::SUCCESS);
    EXPECT_EQ(out, 5);
    EXPECT_EQ(ring.pop(&out).value, co::Result::NOT_FOUND);
}

TEST(RingTest, NonTrivialEmplacePopOverwriteAndDestruction) {
    TrackedRingItem::reset();

    {
        co::Ring<TrackedRingItem, 2> ring;
        ring.bOverwrite = true;

        ASSERT_EQ(ring.emplace(100).value, co::Result::SUCCESS);
        ASSERT_EQ(ring.emplace(200).value, co::Result::SUCCESS);
        EXPECT_EQ(TrackedRingItem::liveCount(), 2);

        // Overwriting evicts 100 and destroys it.
        ASSERT_EQ(ring.emplace(300).value, co::Result::SUCCESS);
        EXPECT_EQ(TrackedRingItem::liveCount(), 2);

        TrackedRingItem popped(0);
        ASSERT_EQ(ring.pop(&popped).value, co::Result::SUCCESS);
        EXPECT_EQ(popped.value, 200);
        EXPECT_EQ(TrackedRingItem::liveCount(), 2); // 300 in ring + popped

        // 300 remains in ring and must be destroyed when ring leaves scope.
    }

    EXPECT_EQ(TrackedRingItem::liveCount(), 0);
}
