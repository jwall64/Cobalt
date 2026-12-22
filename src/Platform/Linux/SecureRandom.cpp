#include <Cobalt/Platform/PlatformDefines.hpp>

#ifdef CO_PLATFORM_LINUX

#include <Cobalt/Platform/SecureRandom.hpp>

#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <unistd.h>

co::Result co::secureRandom(Span<u8> buffer) noexcept {

    if(buffer.length() == 0) return co::Result::INVALID_ARGUMENT;

    int fd = ::open("/dev/urandom", O_RDONLY);
    if(fd == -1) return co::Result::IO_ERROR;

    size_t totalRead = 0;
    while(totalRead < buffer.length()) {
        ssize_t justRead = ::read(fd, buffer.data() + totalRead, buffer.length() - totalRead);
        if(justRead < 0) {
            if(errno == EINTR) continue;
            ::close(fd);
            return co::Result::IO_ERROR;
        }
        if(justRead == 0) {
            ::close(fd);
            return co::Result::UNEXPECTED_END_OF_STREAM;
        }
        totalRead += static_cast<size_t>(justRead);
    }

    ::close(fd);
    return co::Result::SUCCESS;
}

#endif
