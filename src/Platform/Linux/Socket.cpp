#include <Cobalt/Platform/PlatformDefines.hpp>

#if defined(CO_PLATFORM_LINUX)

#include <Cobalt/Platform/Socket.hpp>

#include "LinuxUtil.hpp"

#include <unistd.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <arpa/inet.h>


co::Writer co::Socket::writer() noexcept {
    return {
        .impl = reinterpret_cast<void*>(static_cast<intptr_t>(_mHandle)),
        .pfnWrite = co::linux::writeFd
    };
}

co::Reader co::Socket::reader() noexcept {
    return {
        .impl = reinterpret_cast<void*>(static_cast<intptr_t>(_mHandle)),
        .pfnRead = co::linux::readFd
    };
}

void co::Socket::close() noexcept {
    if(_mHandle) {
        ::close(_mHandle);
        _mHandle = 0;
    }
}

co::Result co::Socket::connectIPv4(u32 address, u16 port, SocketType type, Socket* outSocket) noexcept {
    if(outSocket == nullptr) {
        return co::Result::INVALID_ARGUMENT;
    }

    int sockType;
    if(type == SocketType::TCP) {
        sockType = SOCK_STREAM;
    } else if(type == SocketType::UDP) {
        sockType = SOCK_DGRAM;
    } else {
        return co::Result::INVALID_ARGUMENT;
    }

    int fd = ::socket(AF_INET, sockType, 0);

    if(fd < 0) {
        return co::Result::IO_ERROR;
    }

    sockaddr_in addr = {
        .sin_family = AF_INET,
        .sin_port = htons(port),
        .sin_addr = {
            .s_addr = address
        }
    };

    if(::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(sockaddr_in)) < 0) {
        ::close(fd);
        return co::Result::IO_ERROR;
    }

    outSocket->close();
    outSocket->_mHandle = fd;
    return co::Result::SUCCESS;
}


co::Result co::ServerSocket::accept(Socket* client) noexcept {
    if(_mHandle == 0) {
        return co::Result::UNINITIALIZED;
    }
    if(client == nullptr) {
        return co::Result::INVALID_ARGUMENT;
    }

    int serverFd = _mHandle;
    int clientFd;
    if((clientFd = ::accept(serverFd, nullptr, nullptr)) < 0) {
        return co::Result::IO_ERROR;
    }

    client->close();
    client->_mHandle = clientFd;
    return co::Result::SUCCESS;
}

void co::ServerSocket::close() noexcept {
    if(_mHandle) {
        ::close(_mHandle);
        _mHandle = 0;
    }
}

co::Result co::ServerSocket::listen(u16 port, SocketType type, ServerSocket *outSocket) noexcept {
    if(outSocket == nullptr) {
        return co::Result::INVALID_ARGUMENT;
    }

    int sockType;
    if(type == SocketType::TCP) {
        sockType = SOCK_STREAM;
    } else if(type == SocketType::UDP) {
        sockType = SOCK_DGRAM;
    } else {
        return co::Result::INVALID_ARGUMENT;
    }

    int fd = ::socket(AF_INET, sockType, 0);

    if(fd < 0) {
        return co::Result::IO_ERROR;
    }

    sockaddr_in addr = {
        .sin_family = AF_INET,
        .sin_port = htons(port),
        .sin_addr = {
            .s_addr = INADDR_ANY
        }
    };

    if(::bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        ::close(fd);
        return co::Result::IO_ERROR;
    }

    if(::listen(fd, 10) < 0) {
        ::close(fd);
        return co::Result::IO_ERROR;
    }

    outSocket->close();
    outSocket->_mHandle = fd;
    return co::Result::SUCCESS;
}

#endif
