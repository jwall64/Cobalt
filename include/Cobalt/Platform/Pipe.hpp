#pragma once

#include <Cobalt/Core/Types.hpp>
#include <Cobalt/Core/Result.hpp>
#include <Cobalt/Core/Stream.hpp>

#include <Cobalt/Platform/PlatformDefines.hpp>

#if defined(CO_PLATFORM_WINDOWS)
#include <Cobalt/Platform/WindowsApi.hpp>
#endif

namespace co {

class CO_API Pipe {
public:

    Pipe() noexcept = default;
    Pipe(const Pipe&) = delete;
    Pipe(Pipe&& other) noexcept :
        _mReadEndHandle(other._mReadEndHandle),
        _mWriteEndHandle(other._mWriteEndHandle)
    {
        other._mReadEndHandle = 0;
        other._mWriteEndHandle = 0;
    }
    ~Pipe() noexcept { close(); }

    Pipe& operator=(const Pipe&) = delete;
    Pipe& operator=(Pipe&& other) noexcept {
        if(&other == this) return *this;
        close();
        _mReadEndHandle = other._mReadEndHandle;
        _mWriteEndHandle = other._mWriteEndHandle;
        other._mReadEndHandle = 0;
        other._mWriteEndHandle = 0;
        return *this;
    }

    operator Reader() noexcept { return reader(); }
    operator Writer() noexcept { return writer(); }

    Reader reader() noexcept;
    Writer writer() noexcept;

    void close() noexcept;
    void closeWriter() noexcept;

    static Result create(Pipe* outPipe) noexcept;

private:

#if defined(CO_PLATFORM_LINUX)
    int _mReadEndHandle = 0;
    int _mWriteEndHandle = 0;
#elif defined(CO_PLATFORM_WINDOWS)
    HANDLE _mReadEndHandle = 0;
    HANDLE _mWriteEndHandle = 0;
#endif

};

}
