#include <gtest/gtest.h>

#include <Cobalt/Platform/Thread.hpp>
#include <Cobalt/Platform/Time.hpp>

#include <atomic>

namespace {

struct ThreadPayload {
    std::atomic<bool>* started = nullptr;
    std::atomic<bool>* release = nullptr;
    co::i32 returnValue = 0;
};

co::i32 returnImmediately(void* userData) noexcept {
    auto* value = static_cast<co::i32*>(userData);
    return *value;
}

co::i32 waitForSignal(void* userData) noexcept {
    auto* payload = static_cast<ThreadPayload*>(userData);
    payload->started->store(true);
    while (!payload->release->load()) {
        co::sleep(1);
    }
    return payload->returnValue;
}

co::i32 incrementCounter(void* userData) noexcept {
    auto* counter = static_cast<std::atomic<int>*>(userData);
    counter->fetch_add(1);
    return 0;
}

} // namespace

TEST(ThreadTest, SleepWaitsAtLeastRequestedDuration) {
    ASSERT_EQ(co::sleep(0), co::Result::SUCCESS);

    const co::u64 start = co::getCurrentTime();
    ASSERT_EQ(co::sleep(30), co::Result::SUCCESS);
    const co::u64 elapsed = co::getCurrentTime() - start;
    EXPECT_GE(elapsed, 20ULL);
}

TEST(ThreadTest, DefaultConstructedThreadIsSafe) {
    co::Thread thread;
    EXPECT_FALSE(thread.isRunning());
    EXPECT_EQ(thread.join(nullptr), co::Result::SUCCESS);
    EXPECT_EQ(thread.detach(), co::Result::SUCCESS);
}

TEST(ThreadTest, CreateValidatesArguments) {
    EXPECT_EQ(co::Thread::create(returnImmediately, nullptr, nullptr), co::Result::INVALID_ARGUMENT);

    co::Thread thread;
    EXPECT_EQ(co::Thread::create(nullptr, nullptr, &thread), co::Result::INVALID_ARGUMENT);
}

TEST(ThreadTest, CreateJoinAndReturnValue) {
    co::i32 expected = 42;
    co::Thread thread;
    ASSERT_EQ(co::Thread::create(returnImmediately, &expected, &thread), co::Result::SUCCESS);

    co::i32 ret = -1;
    ASSERT_EQ(thread.join(&ret), co::Result::SUCCESS);
    EXPECT_EQ(ret, 42);
    EXPECT_FALSE(thread.isRunning());
}

TEST(ThreadTest, JoinAfterThreadAlreadyFinishedPreservesReturnValue) {
    co::i32 expected = 99;
    co::Thread thread;
    ASSERT_EQ(co::Thread::create(returnImmediately, &expected, &thread), co::Result::SUCCESS);

    // Ensure the worker finishes before join() is called.
    while (thread.isRunning()) {
        co::sleep(1);
    }

    co::i32 ret = -1;
    ASSERT_EQ(thread.join(&ret), co::Result::SUCCESS);
    EXPECT_EQ(ret, 99);
}

TEST(ThreadTest, IsRunningTracksThreadLifetime) {
    std::atomic<bool> started{ false };
    std::atomic<bool> release{ false };
    ThreadPayload payload{ &started, &release, 7 };

    co::Thread thread;
    ASSERT_EQ(co::Thread::create(waitForSignal, &payload, &thread), co::Result::SUCCESS);

    while (!started.load()) {
        co::sleep(1);
    }
    EXPECT_TRUE(thread.isRunning());

    release.store(true);
    co::i32 ret = 0;
    ASSERT_EQ(thread.join(&ret), co::Result::SUCCESS);
    EXPECT_EQ(ret, 7);
    EXPECT_FALSE(thread.isRunning());
}

TEST(ThreadTest, DetachAllowsThreadToCompleteAndReusesSlots) {
    std::atomic<int> counter{ 0 };
    constexpr int kCount = 16;

    for (int i = 0; i < kCount; ++i) {
        co::Thread thread;
        ASSERT_EQ(co::Thread::create(incrementCounter, &counter, &thread), co::Result::SUCCESS);
        ASSERT_EQ(thread.detach(), co::Result::SUCCESS);
        EXPECT_FALSE(thread.isRunning());
    }

    for (int i = 0; i < 200 && counter.load() < kCount; ++i) {
        co::sleep(5);
    }
    EXPECT_EQ(counter.load(), kCount);
}
