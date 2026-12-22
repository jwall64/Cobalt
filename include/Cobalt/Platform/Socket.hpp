#pragma once

#include <Cobalt/Core/Types.hpp>
#include <Cobalt/Core/String.hpp>
#include <Cobalt/Core/Result.hpp>

#include <Cobalt/Platform/PlatformDefines.hpp>

#ifdef CO_PLATFORM_WINDOWS
#include <winsock2.h>
#include <Cobalt/Platform/WindowsApi.hpp>
#endif

namespace co {

enum class SocketType {
    TCP,
    UDP
};


class CO_API Socket {
public:

    ~Socket() noexcept {
        close();
    }

    Writer writer() noexcept;
    Reader reader() noexcept;

    inline operator Writer() noexcept {
        return writer();
    }
    inline operator Reader() noexcept {
        return reader();
    }

    bool isClosed() const noexcept {
        return _mHandle == 0;
    }
    void close() noexcept;

    static Result connectIPv4(u32 address, u16 port, SocketType type, Socket* outSocket) noexcept;

private:
#ifdef CO_PLATFORM_LINUX
    int _mHandle = 0;
#elif defined(CO_PLATFORM_WINDOWS)
    SOCKET _mHandle = 0;
#endif

    friend class ServerSocket;

};


class CO_API ServerSocket {
public:

    ~ServerSocket() noexcept {
        close();
    }

    Result accept(Socket* client) noexcept;

    bool isClosed() const noexcept {
        return _mHandle == 0;
    }
    void close() noexcept;

    static Result listen(u16 port, SocketType type, ServerSocket* outSocket) noexcept;

private:
#ifdef CO_PLATFORM_LINUX
    int _mHandle = 0;
#elif defined(CO_PLATFORM_WINDOWS)
    SOCKET _mHandle = 0;
#endif

};



}
