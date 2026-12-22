#include <Cobalt/Platform/PlatformDefines.hpp>

#ifdef CO_PLATFORM_WINDOWS

#include <Cobalt/Core/Result.hpp>
#include <Cobalt/Platform/Synchronization.hpp>
#include <Cobalt/Platform/Logging.hpp>

#include "WindowsUtil.hpp"

co::Mutex::~Mutex() noexcept {
    DeleteCriticalSection(&_mHandle);
}

void co::Mutex::lock() noexcept {
    EnterCriticalSection(&_mHandle);
}

void co::Mutex::unlock() noexcept {
    LeaveCriticalSection(&_mHandle);
}

co::Result co::Mutex::create(Mutex* out) noexcept {
    if(!InitializeCriticalSectionAndSpinCount(&out->_mHandle, 0x00000400)) {
        return co::Result::THREAD_ERROR;
    }
    return co::Result::SUCCESS;
}



co::Condition::~Condition() noexcept {
    broadcast();
}

void co::Condition::signal() noexcept {
    WakeConditionVariable(&_mHandle);
}
void co::Condition::broadcast() noexcept {
    WakeAllConditionVariable(&_mHandle);
}
void co::Condition::wait(Mutex& mutex) noexcept {
    SleepConditionVariableCS(&_mHandle, &mutex._mHandle, INFINITE);
}

co::Result co::Condition::create(Condition* out) noexcept {
    InitializeConditionVariable(&out->_mHandle);
    return co::Result::SUCCESS;
}



co::Latch::~Latch() noexcept {
    InterlockedExchange(&_mCount, 0);
    WakeByAddressAll(&_mCount);
}

void co::Latch::increment() noexcept {
    InterlockedIncrement(&_mCount);
}

void co::Latch::decrement() noexcept {
    if(InterlockedDecrement(&_mCount) == 0) {
        WakeByAddressAll(&_mCount);
    }
}

void co::Latch::wait() noexcept {
    LONG current = _mCount;
    while(current > 0) {
        WaitOnAddress(&_mCount, &current, sizeof(LONG), INFINITE);
        current = _mCount;
    }
}

co::Result co::Latch::create(usize count, Latch* out) noexcept {
    out->_mCount = count;
    return co::Result::SUCCESS;
}


#endif 
