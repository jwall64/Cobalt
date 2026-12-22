#include <gtest/gtest.h>

#include <Cobalt/Platform/Synchronization.hpp>
#include <Cobalt/Platform/Thread.hpp>

#include <atomic>
#include <thread>
#include <vector>

TEST(SynchronizationTest, MutexAndFrameLockProtectSharedCounter) {
    co::Mutex mutex;
    ASSERT_EQ(co::Mutex::create(&mutex), co::Result::SUCCESS);

    int counter = 0;
    constexpr int kThreads = 8;
    constexpr int kIterations = 5000;

    std::vector<std::thread> threads;
    threads.reserve(kThreads);
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&]() {
            for (int i = 0; i < kIterations; ++i) {
                auto lock = mutex.frameLock();
                ++counter;
            }
        });
    }

    for (auto& t : threads) {
        t.join();
    }

    EXPECT_EQ(counter, kThreads * kIterations);
}

TEST(SynchronizationTest, ConditionSignalWakesWaiter) {
    co::Mutex mutex;
    co::Condition cond;
    ASSERT_EQ(co::Mutex::create(&mutex), co::Result::SUCCESS);
    ASSERT_EQ(co::Condition::create(&cond), co::Result::SUCCESS);

    bool ready = false;
    std::atomic<bool> observed{ false };

    std::thread waiter([&]() {
        auto lock = mutex.frameLock();
        while (!ready) {
            cond.wait(mutex);
        }
        observed.store(true);
    });

    co::sleep(10);
    {
        auto lock = mutex.frameLock();
        ready = true;
        cond.signal();
    }

    waiter.join();
    EXPECT_TRUE(observed.load());
}

TEST(SynchronizationTest, ConditionBroadcastWakesAllWaiters) {
    co::Mutex mutex;
    co::Condition cond;
    ASSERT_EQ(co::Mutex::create(&mutex), co::Result::SUCCESS);
    ASSERT_EQ(co::Condition::create(&cond), co::Result::SUCCESS);

    constexpr int kWaiters = 6;
    bool go = false;
    std::atomic<int> arrived{ 0 };
    std::atomic<int> woken{ 0 };

    std::vector<std::thread> waiters;
    waiters.reserve(kWaiters);
    for (int i = 0; i < kWaiters; ++i) {
        waiters.emplace_back([&]() {
            auto lock = mutex.frameLock();
            arrived.fetch_add(1);
            while (!go) {
                cond.wait(mutex);
            }
            woken.fetch_add(1);
        });
    }

    while (arrived.load() < kWaiters) {
        co::sleep(1);
    }

    {
        auto lock = mutex.frameLock();
        go = true;
        cond.broadcast();
    }

    for (auto& t : waiters) {
        t.join();
    }
    EXPECT_EQ(woken.load(), kWaiters);
}

TEST(SynchronizationTest, LatchDefaultConstructedIsSafeAndZeroCountReturnsImmediately) {
    co::Latch uninit;
    (void)uninit;

    co::Latch latch;
    ASSERT_EQ(co::Latch::create(0, &latch), co::Result::SUCCESS);
    latch.wait();
}

TEST(SynchronizationTest, LatchCoordinatesMultipleThreadsWithIncrementAndDecrement) {
    constexpr int kWorkers = 4;

    for (int round = 0; round < 50; ++round) {
        co::Latch latch;
        ASSERT_EQ(co::Latch::create(kWorkers, &latch), co::Result::SUCCESS);
        latch.increment();

        std::atomic<int> done{ 0 };
        std::vector<std::thread> workers;
        workers.reserve(kWorkers);
        for (int i = 0; i < kWorkers; ++i) {
            workers.emplace_back([&]() {
                done.fetch_add(1);
                latch.decrement();
            });
        }

        // Release the extra count from increment().
        latch.decrement();
        latch.wait();
        EXPECT_EQ(done.load(), kWorkers);

        for (auto& w : workers) {
            w.join();
        }
    }
}
