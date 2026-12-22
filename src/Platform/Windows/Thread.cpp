#include "Cobalt/Platform/Thread.hpp"
#include <Cobalt/Platform/PlatformDefines.hpp>

#ifdef CO_PLATFORM_WINDOWS

#include <Cobalt/Core/Result.hpp>
#include <Cobalt/Core/Assert.hpp>
#include <Cobalt/Platform/Thread.hpp>
#include <Cobalt/Platform/Logging.hpp>
#include <Cobalt/Platform/Synchronization.hpp>
#include <Cobalt/Utility/Pool.hpp>

#include "Platform/ThreadPool.hpp"

#include "WindowsUtil.hpp"

#include <atomic>


co::Result co::sleep(u32 millis) noexcept {
    Sleep(millis);
    return Result::SUCCESS;
}


namespace {

DWORD WINAPI _threadEntryPoint(void* data) noexcept{
    co::ThreadData* threadData = static_cast<co::ThreadData*>(data);

    i32 result = threadData->function(threadData->userData);
    threadData->result = result;

    int old = threadData->refCount.fetch_sub(1);
    if(old == 1) {
        auto lock = co::gThreadMutex.frameLock();
        co::gThreadPool.pop(threadData);
    }

    return static_cast<DWORD>(result);
}

}

co::Thread::~Thread() noexcept {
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

    int old = data->refCount.fetch_sub(1);
    if(old == 1) {
        if(outReturnValue) *outReturnValue = data->result;
        CloseHandle(data->handle);
        auto lock = gThreadMutex.frameLock();
        gThreadPool.pop(data);
    }
    else {
        HANDLE handle = data->handle;
        DWORD result = WaitForSingleObject(handle, INFINITE);
        if(result != WAIT_OBJECT_0) {
            CloseHandle(handle);
            return co::Result::THREAD_ERROR;
        }
        if(outReturnValue) {
            DWORD rc;
            GetExitCodeThread(handle, &rc);
            *outReturnValue = static_cast<i32>(rc);
        }

        CloseHandle(handle);
    }


    return co::Result::SUCCESS;
}

co::Result co::Thread::detach() noexcept {

    if(_pHandle) {

        ThreadData* data = static_cast<ThreadData*>(_pHandle);
        _pHandle = nullptr;

        int old = data->refCount.fetch_sub(1);
        if(old == 1) {
            CloseHandle(data->handle);
            auto lock = gThreadMutex.frameLock();
            gThreadPool.pop(data);
        }
        else {
            if(!CloseHandle(data->handle)) {
                return co::Result::THREAD_ERROR;
            }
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

    threadData->handle = CreateThread(
        nullptr,
        0,
        _threadEntryPoint,
        threadData,
        0,
        nullptr);

    if(threadData->handle == nullptr) {
        co::log(co::LogLevel::DEBUG, "Thread create failed");
        auto lock = gThreadMutex.frameLock();
        gThreadPool.pop(threadData);
        return co::Result::THREAD_ERROR;
    }

    outThread->_pHandle = threadData;
    return co::Result::SUCCESS;
}


#endif
