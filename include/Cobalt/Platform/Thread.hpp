#pragma once

#include <Cobalt/Core/Types.hpp>
#include <Cobalt/Core/String.hpp>
#include <Cobalt/Core/Result.hpp>
#include <Cobalt/Core/Span.hpp>

#include <Cobalt/Platform/PlatformDefines.hpp>

#ifndef CO_MAX_THREADS
#define CO_MAX_THREADS 256
#endif

namespace co {


Result CO_API sleep(u32 millis) noexcept;


class CO_API Thread {
public:
   
    ~Thread() noexcept;

    typedef i32 (*EntryPointFunction)(void* userData) noexcept;

    bool isRunning() const noexcept;

    Result join(i32* outReturnValue) noexcept;
    Result detach() noexcept;

    static Result create(EntryPointFunction function, void* userData, Thread* outThread) noexcept;

private:

    void* _pHandle = nullptr;
};


} // namespace co
