#include <Cobalt/Platform/PlatformDefines.hpp>
#ifdef CO_PLATFORM_LINUX

#include "Platform/Memory.hpp"

#include <Cobalt/Core/Assert.hpp>

#include <cerrno>
#include <sys/mman.h>
#include <unistd.h>

namespace {

co::Result errnoToResult(int err) noexcept {
    switch (err) {
        case EINVAL:
            return co::Result::INVALID_ARGUMENT;
        case ENOMEM:
            return co::Result::OUT_OF_MEMORY;
        case EACCES:
        case EPERM:
            return co::Result::PERMISSION_ERROR;
        default:
            return co::Result::OS_ERROR;
    }
}

} // namespace

usize co::pageSize() {
    static const usize size = []() noexcept -> usize {
        long ps = ::sysconf(_SC_PAGESIZE);
        CO_ASSERT(ps > 0);
        return static_cast<usize>(ps);
    }();
    return size;
}

co::Result co::mapMemory(usize amount, void** outMemory) {
    if (outMemory == nullptr || amount == 0) {
        return Result::INVALID_ARGUMENT;
    }

    void* ptr = ::mmap(nullptr, amount, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (ptr == MAP_FAILED) {
        return errnoToResult(errno);
    }

    *outMemory = ptr;
    return Result::SUCCESS;
}

co::Result co::unmapMemory(void* ptr, usize amount) {
    if (ptr == nullptr || amount == 0) {
        return Result::INVALID_ARGUMENT;
    }

    if (::munmap(ptr, amount) != 0) {
        return errnoToResult(errno);
    }

    return Result::SUCCESS;
}

co::Result co::commitMemory(void* ptr, usize amount) {
    if (ptr == nullptr || amount == 0) {
        return Result::INVALID_ARGUMENT;
    }

    if (::mprotect(ptr, amount, PROT_READ | PROT_WRITE) != 0) {
        return errnoToResult(errno);
    }

    return Result::SUCCESS;
}

co::Result co::decommitMemory(void* ptr, usize amount) {
    if (ptr == nullptr || amount == 0) {
        return Result::INVALID_ARGUMENT;
    }

    if (::mprotect(ptr, amount, PROT_NONE) != 0) {
        return errnoToResult(errno);
    }

    if (::madvise(ptr, amount, MADV_DONTNEED) != 0) {
        return errnoToResult(errno);
    }

    return Result::SUCCESS;
}

#endif // CO_PLATFORM_LINUX
