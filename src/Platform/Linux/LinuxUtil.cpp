#include <Cobalt/Platform/PlatformDefines.hpp>
#ifdef CO_PLATFORM_LINUX

#include "LinuxUtil.hpp"
#include <Cobalt/Core/Result.hpp>

#include <errno.h>
#include <unistd.h>

co::Result co::linux::writeFd(void* impl, const void* data, usize length, usize* bytesWritten) noexcept {

    int fd = static_cast<int>(reinterpret_cast<intptr_t>(impl));

    ssize_t result = ::write(fd, data, length);
    if(result < 0) {
        return co::Result::IO_ERROR;
    }
    if(bytesWritten) {
        *bytesWritten = static_cast<usize>(result);
    }
    return co::Result::SUCCESS;
}

co::Result co::linux::readFd(void* impl, void* data, usize length, usize* bytesRead) noexcept {

    int fd = static_cast<int>(reinterpret_cast<intptr_t>(impl));

    ssize_t result;
    do {
        result = ::read(fd, data, length);
    } while(result < 0 && errno == EINTR);

    if(result < 0) {
        if(bytesRead) {
            *bytesRead = 0;
        }
        return co::Result::IO_ERROR;
    }
    if(result == 0) {
        if(bytesRead) {
            *bytesRead = 0;
        }
        return co::Result::END_OF_STREAM;
    }
    if(bytesRead) {
        *bytesRead = static_cast<usize>(result);
    }
    return co::Result::SUCCESS;
}

#endif
