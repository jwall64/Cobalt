#pragma once

#include <Cobalt/Platform/PlatformDefines.hpp>
#include <Cobalt/Platform/Process.hpp>
#include <Cobalt/Core/Result.hpp>

#if defined(CO_PLATFORM_LINUX)

#include <pthread.h>
#include <atomic>

#elif defined(CO_PLATFORM_WINDOWS)

#include <Cobalt/Platform/WindowsApi.hpp>

#endif

namespace co {

class CO_API Mutex {
public:

    Mutex() noexcept = default;
    ~Mutex() noexcept;

    void lock() noexcept;
    void unlock() noexcept;

    static Result create(Mutex* out) noexcept;

private:

#if defined(CO_PLATFORM_LINUX)
    pthread_mutex_t _mHandle;
#elif defined(CO_PLATFORM_WINDOWS)
    CRITICAL_SECTION _mHandle;
#else
    static_assert(false, "Unsupported platform");
#endif

public:

    struct CO_API FrameLock {
        ~FrameLock() noexcept {
            mutex->unlock();
        }
        Mutex* mutex;
    };

    [[nodiscard]] FrameLock frameLock() noexcept {
        lock();
        return { .mutex = this };
    }

    friend class Condition;
};


class CO_API Condition {
public:

    Condition() noexcept = default;
    ~Condition() noexcept;

    void signal() noexcept;
    void broadcast() noexcept;
    void wait(Mutex& mutex) noexcept;

    static Result create(Condition* out) noexcept;

private:

#if defined(CO_PLATFORM_LINUX)
    pthread_cond_t _mHandle;
#elif defined(CO_PLATFORM_WINDOWS)
    CONDITION_VARIABLE _mHandle;
#else
    static_assert(false, "Unsupported platform");
#endif

};


class CO_API Latch {
public:

    ~Latch() noexcept;

    void increment() noexcept;
    void decrement() noexcept;
    void wait() noexcept;
    static Result create(usize count, Latch* out) noexcept;

private:

#if defined(CO_PLATFORM_LINUX)
    pthread_mutex_t _mMutex{};
    pthread_cond_t _mCondition{};
    std::atomic_int _mCount{ 0 };
    bool _bInitialized = false;
#elif defined(CO_PLATFORM_WINDOWS)
    LONG _mCount;
#else
    static_assert(false, "Unsupported platform");
#endif

};

} // namespace co
