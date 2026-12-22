#include "Cobalt/Core/Types.hpp"
#include <Cobalt/Platform/PlatformDefines.hpp>

#ifdef CO_PLATFORM_LINUX

#include <Cobalt/Core/Result.hpp>
#include <Cobalt/Core/Assert.hpp>
#include <Cobalt/Platform/Thread.hpp>
#include <Cobalt/Platform/Logging.hpp>
#include <Cobalt/Platform/Synchronization.hpp>
#include <Cobalt/Utility/Pool.hpp>

#include "Platform/ThreadPool.hpp"

#include <pthread.h>
#include <atomic>


co::Result co::sleep(u32 millis) noexcept {
    timespec ts{};
    ts.tv_nsec = static_cast<long>(millis % 1000) * 1000000L;
    ts.tv_sec = static_cast<time_t>(millis / 1000);

    while(true) {
        int rc = nanosleep(&ts, &ts);
        if(rc == -1) {
            if(errno == EINTR) {
                continue;
            }
            if(errno == EINVAL) {
                return Result::INVALID_ARGUMENT;
            }
        } else {
            return Result::SUCCESS;
        }
    }
}


namespace {

void* _threadEntryPoint(void* data) noexcept {
    co::ThreadData* threadData = static_cast<co::ThreadData*>(data);

    i32 result = threadData->function(threadData->userData);
    
    int old = threadData->refCount.fetch_sub(1);
    if(old == 1) {
        auto lock = co::gThreadMutex.frameLock();
        co::gThreadPool.pop(threadData);
    } 

    return reinterpret_cast<void*>(static_cast<intptr_t>(result));
}

} // namespace


co::Thread::~Thread() {
    detach();
}


bool co::Thread::isRunning() const noexcept {
    if(_pHandle == nullptr) return false;

    ThreadData* data = static_cast<ThreadData*>(_pHandle);
    return data->refCount == 2;
}


co::Result co::Thread::join(i32* outReturnValue) noexcept {

    if(!_pHandle) return co::Result::SUCCESS;

    ThreadData* data = static_cast<ThreadData*>(_pHandle);
    _pHandle = nullptr;

    void* ret = nullptr;
    int result = pthread_join(data->handle, &ret);
    {
        auto lock = gThreadMutex.frameLock();
        gThreadPool.pop(data);
    }
    if(result != 0) {
        return co::Result::THREAD_ERROR;
    }
    if(outReturnValue) {
        *outReturnValue = static_cast<i32>(reinterpret_cast<intptr_t>(ret));
    }

    return co::Result::SUCCESS;
}

co::Result co::Thread::detach() noexcept {

    if(_pHandle) {

        ThreadData* data = static_cast<ThreadData*>(_pHandle);
        _pHandle = nullptr;

        int result = pthread_detach(data->handle);
        int old = data->refCount.fetch_sub(1);
        if(old == 1) {
            auto lock = gThreadMutex.frameLock();
            gThreadPool.pop(data);
        }
        if(result != 0) {
            return co::Result::THREAD_ERROR;
        }
    }

    return co::Result::SUCCESS;

}

co::Result co::Thread::create(EntryPointFunction function, void* userData, Thread* outThread) noexcept {

    CO_ASSERT(!co::initializeThreading().error());

    if(function == nullptr || outThread == nullptr) return Result::INVALID_ARGUMENT;

    ThreadData* threadData;
    {
        auto lock = gThreadMutex.frameLock();
        CO_CHECK(gThreadPool.push(&threadData));
    }

    threadData->function = function; 
    threadData->userData = userData;
    threadData->refCount = 2;

    int result = pthread_create(&threadData->handle, nullptr, _threadEntryPoint, threadData);
    if(result != 0) {
        co::log(co::LogLevel::DEBUG, "Thread create failed: ", result);
        auto lock = gThreadMutex.frameLock();
        gThreadPool.pop(threadData);
        return co::Result::THREAD_ERROR;
    }

    outThread->_pHandle = threadData;
    return co::Result::SUCCESS;

}

#endif 
