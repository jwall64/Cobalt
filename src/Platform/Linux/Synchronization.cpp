#include <Cobalt/Platform/PlatformDefines.hpp>

#ifdef CO_PLATFORM_LINUX

#include <Cobalt/Core/Result.hpp>
#include <Cobalt/Platform/Synchronization.hpp>

#include <pthread.h>

co::Mutex::~Mutex() noexcept {
    ::pthread_mutex_destroy(&_mHandle);
}

void co::Mutex::lock() noexcept {
    ::pthread_mutex_lock(&_mHandle);
}


void co::Mutex::unlock() noexcept {
    ::pthread_mutex_unlock(&_mHandle);
}

co::Result co::Mutex::create(Mutex* out) noexcept {

    int rc = ::pthread_mutex_init(&out->_mHandle, nullptr);
    if(rc != 0) {
        return co::Result::THREAD_ERROR;
    }

    return co::Result::SUCCESS;
}



co::Condition::~Condition() noexcept {
    ::pthread_cond_broadcast(&_mHandle);
    ::pthread_cond_destroy(&_mHandle);
}

void co::Condition::signal() noexcept {
    ::pthread_cond_signal(&_mHandle);
}
void co::Condition::broadcast() noexcept {
    ::pthread_cond_broadcast(&_mHandle);
}
void co::Condition::wait(Mutex& mutex) noexcept {
    ::pthread_cond_wait(&_mHandle, &mutex._mHandle);
}

co::Result co::Condition::create(Condition* out) noexcept {
    int rc = ::pthread_cond_init(&out->_mHandle, nullptr);
    if(rc != 0) {
        return co::Result::THREAD_ERROR;
    }
    return co::Result::SUCCESS;
}



co::Latch::~Latch() noexcept {
    if(_bInitialized) {
        ::pthread_mutex_lock(&_mMutex);
        ::pthread_cond_broadcast(&_mCondition);
        ::pthread_mutex_unlock(&_mMutex);
        ::pthread_cond_destroy(&_mCondition);
        ::pthread_mutex_destroy(&_mMutex);
        _bInitialized = false;
    }   
}

void co::Latch::increment() noexcept {
    ::pthread_mutex_lock(&_mMutex);
    _mCount.fetch_add(1);
    ::pthread_mutex_unlock(&_mMutex);
}

void co::Latch::decrement() noexcept {
    ::pthread_mutex_lock(&_mMutex);
    int prev = _mCount.fetch_sub(1);
    if(prev == 1) {
        ::pthread_cond_broadcast(&_mCondition);
    }
    ::pthread_mutex_unlock(&_mMutex);
}

void co::Latch::wait() noexcept {
    ::pthread_mutex_lock(&_mMutex);
    while(_mCount.load() > 0) {
        ::pthread_cond_wait(&_mCondition, &_mMutex);
    }
    ::pthread_mutex_unlock(&_mMutex);
}

co::Result co::Latch::create(usize count, Latch* out) noexcept {
    if(out == nullptr) {
        return co::Result::INVALID_ARGUMENT;
    }

    int rc = ::pthread_cond_init(&out->_mCondition, nullptr);
    if(rc != 0) {
        return co::Result::THREAD_ERROR;
    }

    rc = ::pthread_mutex_init(&out->_mMutex, nullptr);
    if(rc != 0) {
        ::pthread_cond_destroy(&out->_mCondition);
        return co::Result::THREAD_ERROR;
    }

    out->_mCount = static_cast<int>(count);
    out->_bInitialized = true;
    return co::Result::SUCCESS;

}


#endif 
