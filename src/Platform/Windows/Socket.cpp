#include <Cobalt/Platform/PlatformDefines.hpp>

#if defined(CO_PLATFORM_WINDOWS)

#include <Cobalt/Platform/Socket.hpp>

#include <Cobalt/Core/Math.hpp>

#include "WindowsUtil.hpp"

#include <limits>


namespace {

bool _initWinsock() noexcept {
    WSADATA wsaData;
    return WSAStartup(MAKEWORD(2, 2), &wsaData) == 0;
}

co::Result _writeSocket(void* impl, const void* data, usize length, usize* bytesWritten) noexcept {
    SOCKET sock = static_cast<SOCKET>(reinterpret_cast<uintptr_t>(impl));
    if(sock == 0 || sock == INVALID_SOCKET) {
        if(bytesWritten) *bytesWritten = 0;
        return co::Result::UNINITIALIZED;
    }

    int toSend = static_cast<int>(co::min(length, static_cast<usize>(std::numeric_limits<int>::max())));
    int rc = ::send(sock, static_cast<const char*>(data), toSend, 0);
    if(rc == SOCKET_ERROR) {
        if(bytesWritten) *bytesWritten = 0;
        return co::Result::IO_ERROR;
    }
    if(bytesWritten) *bytesWritten = static_cast<usize>(rc);
    return co::Result::SUCCESS;
}

co::Result _readSocket(void* impl, void* data, usize length, usize* bytesRead) noexcept {
    SOCKET sock = static_cast<SOCKET>(reinterpret_cast<uintptr_t>(impl));
    if(sock == 0 || sock == INVALID_SOCKET) {
        if(bytesRead) *bytesRead = 0;
        return co::Result::UNINITIALIZED;
    }

    int toRecv = static_cast<int>(co::min(length, static_cast<usize>(std::numeric_limits<int>::max())));
    int rc = ::recv(sock, static_cast<char*>(data), toRecv, 0);
    if(rc == SOCKET_ERROR) {
        if(bytesRead) *bytesRead = 0;
        return co::Result::IO_ERROR;
    }
    if(bytesRead) *bytesRead = static_cast<usize>(rc);
    if(rc == 0) {
        return co::Result::END_OF_STREAM;
    }
    return co::Result::SUCCESS;
}

}

co::Writer co::Socket::writer() noexcept {
    return {
        .impl = reinterpret_cast<void*>(static_cast<uintptr_t>(_mHandle)),
        .pfnWrite = _writeSocket
    };
}

co::Reader co::Socket::reader() noexcept {
    return {
        .impl = reinterpret_cast<void*>(static_cast<uintptr_t>(_mHandle)),
        .pfnRead = _readSocket
    };
}

void co::Socket::close() noexcept {
    if(_mHandle != 0 && _mHandle != INVALID_SOCKET) {
        SOCKET sock = _mHandle;
        _mHandle = 0;
        closesocket(sock);
    }
    else {
        _mHandle = 0;
    }
}

co::Result co::Socket::connectIPv4(u32 address, u16 port, SocketType type, Socket* outSocket) noexcept {
    if(outSocket == nullptr) {
        return co::Result::INVALID_ARGUMENT;
    }

    static const bool winsockReady = _initWinsock();
    if(!winsockReady) {
        return co::Result::IO_ERROR;
    }

    int sockType;
    if(type == SocketType::TCP) {
        sockType = SOCK_STREAM;
    } else if(type == SocketType::UDP) {
        sockType = SOCK_DGRAM;
    } else {
        return co::Result::INVALID_ARGUMENT;
    }

    SOCKET sock = socket(AF_INET, sockType, 0);

    if(sock == INVALID_SOCKET) {
        return co::Result::IO_ERROR;
    }

    sockaddr_in addr = {
        .sin_family = AF_INET,
        .sin_port = htons(port),
        .sin_addr = {
            .S_un = {
                .S_addr = address
            }
        }
    };

    if(connect(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(sockaddr_in)) == SOCKET_ERROR) {
        closesocket(sock);
        return co::Result::IO_ERROR;
    }

    outSocket->close();
    outSocket->_mHandle = sock;
    return co::Result::SUCCESS;
}


co::Result co::ServerSocket::accept(Socket* client) noexcept {
    if(_mHandle == 0 || _mHandle == INVALID_SOCKET) {
        return co::Result::UNINITIALIZED;
    }
    if(client == nullptr) {
        return co::Result::INVALID_ARGUMENT;
    }

    SOCKET serverSock = _mHandle;
    SOCKET clientSock = ::accept(serverSock, nullptr, nullptr);
    if(clientSock == INVALID_SOCKET) {
        return co::Result::IO_ERROR;
    }

    client->close();
    client->_mHandle = clientSock;
    return co::Result::SUCCESS;
}

void co::ServerSocket::close() noexcept {
    if(_mHandle != 0 && _mHandle != INVALID_SOCKET) {
        SOCKET serverSock = _mHandle;
        _mHandle = 0;
        closesocket(serverSock);
    }
    else {
        _mHandle = 0;
    }
}

co::Result co::ServerSocket::listen(u16 port, SocketType type, ServerSocket *outSocket) noexcept {
    if(outSocket == nullptr) {
        return co::Result::INVALID_ARGUMENT;
    }

    static const bool winsockReady = _initWinsock();
    if(!winsockReady) {
        return co::Result::IO_ERROR;
    }

    int sockType;
    if(type == SocketType::TCP) {
        sockType = SOCK_STREAM;
    } else if(type == SocketType::UDP) {
        sockType = SOCK_DGRAM;
    } else {
        return co::Result::INVALID_ARGUMENT;
    }

    SOCKET sock = socket(AF_INET, sockType, 0);

    if(sock == INVALID_SOCKET) {
        return co::Result::IO_ERROR;
    }

    sockaddr_in addr = {
        .sin_family = AF_INET,
        .sin_port = htons(port),
        .sin_addr = {
            .S_un = {
                .S_addr = INADDR_ANY
            }
        }
    };

    if(bind(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
        closesocket(sock);
        return co::Result::IO_ERROR;
    }

    if(::listen(sock, 10) == SOCKET_ERROR) {
        closesocket(sock);
        return co::Result::IO_ERROR;
    }

    outSocket->close();
    outSocket->_mHandle = sock;
    return co::Result::SUCCESS;
}

#endif
