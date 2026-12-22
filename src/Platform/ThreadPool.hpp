#pragma once

#include <Cobalt/Platform/Thread.hpp>
#include <Cobalt/Platform/PlatformDefines.hpp>
#include <Cobalt/Platform/Synchronization.hpp>

#include <atomic>

#if defined(CO_PLATFORM_LINUX)
#include <pthread.h>
#elif defined(CO_PLATFORM_WINDOWS)
#include <Cobalt/Platform/WindowsApi.hpp>
#endif

namespace co {


struct ThreadData {
    co::Thread::EntryPointFunction function = nullptr;
    void* userData = nullptr;
    std::atomic_int refCount = 0;
#if defined(CO_PLATFORM_LINUX)
    pthread_t handle;
#elif defined(CO_PLATFORM_WINDOWS)
    HANDLE handle = nullptr;
    i32 result = 0;
#else
    static_assert(false, "Threads not supported on this platform");
#endif
};

extern co::Pool<ThreadData> gThreadPool;
extern co::Mutex gThreadMutex;


Result initializeThreading();


}
