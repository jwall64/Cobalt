#include <Cobalt/Platform/PlatformDefines.hpp>
#ifdef CO_PLATFORM_LINUX

#include <Cobalt/Platform/Logging.hpp>

#include <errno.h>
#include <unistd.h>

#include "LinuxUtil.hpp"

namespace {

void writeAllFd(int fd, co::StringView data) noexcept {
    const char* ptr = data.data();
    usize remaining = data.length();
    while(remaining > 0) {
        ssize_t written = ::write(fd, ptr, remaining);
        if(written < 0) {
            if(errno == EINTR) continue;
            return;
        }
        if(written == 0) return;
        ptr += written;
        remaining -= static_cast<usize>(written);
    }
}

} // namespace

void co::printStdout(StringView data) noexcept {
    writeAllFd(STDOUT_FILENO, data);
}

void co::printStderr(StringView data) noexcept {
    writeAllFd(STDERR_FILENO, data);
}

co::Writer co::stdoutWriter() noexcept {
    return co::linux::fdWriter(STDOUT_FILENO);
}

co::Writer co::stderrWriter() noexcept {
    return co::linux::fdWriter(STDERR_FILENO);
}


#endif // NBL_PLATFORM_LINUX
