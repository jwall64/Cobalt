#include <Cobalt/Platform/PlatformDefines.hpp>
#ifdef CO_PLATFORM_WINDOWS

#include "Platform/Memory.hpp"

#include <Cobalt/Core/Assert.hpp>
#include <Cobalt/Platform/WindowsApi.hpp>

namespace {

co::Result lastErrorToResult(DWORD err) noexcept {
    switch (err) {
        case ERROR_INVALID_PARAMETER:
        case ERROR_INVALID_ADDRESS:
            return co::Result::INVALID_ARGUMENT;
        case ERROR_NOT_ENOUGH_MEMORY:
        case ERROR_OUTOFMEMORY:
        case ERROR_COMMITMENT_LIMIT:
            return co::Result::OUT_OF_MEMORY;
        case ERROR_ACCESS_DENIED:
            return co::Result::PERMISSION_ERROR;
        default:
            return co::Result::OS_ERROR;
    }
}

} // namespace

usize co::pageSize() {
    static const usize size = []() noexcept -> usize {
        SYSTEM_INFO info{};
        GetSystemInfo(&info);
        CO_ASSERT(info.dwPageSize > 0);
        return static_cast<usize>(info.dwPageSize);
    }();
    return size;
}

co::Result co::mapMemory(usize amount, void** outMemory) {
    if (outMemory == nullptr || amount == 0) {
        return Result::INVALID_ARGUMENT;
    }

    void* ptr = VirtualAlloc(nullptr, amount, MEM_RESERVE, PAGE_NOACCESS);
    if (ptr == nullptr) {
        return lastErrorToResult(GetLastError());
    }

    *outMemory = ptr;
    return Result::SUCCESS;
}

co::Result co::unmapMemory(void* ptr, usize amount) {
    if (ptr == nullptr || amount == 0) {
        return Result::INVALID_ARGUMENT;
    }

    if (!VirtualFree(ptr, 0, MEM_RELEASE)) {
        return lastErrorToResult(GetLastError());
    }

    return Result::SUCCESS;
}

co::Result co::commitMemory(void* ptr, usize amount) {
    if (ptr == nullptr || amount == 0) {
        return Result::INVALID_ARGUMENT;
    }

    if (VirtualAlloc(ptr, amount, MEM_COMMIT, PAGE_READWRITE) == nullptr) {
        return lastErrorToResult(GetLastError());
    }

    return Result::SUCCESS;
}

co::Result co::decommitMemory(void* ptr, usize amount) {
    if (ptr == nullptr || amount == 0) {
        return Result::INVALID_ARGUMENT;
    }

    if (!VirtualFree(ptr, amount, MEM_DECOMMIT)) {
        return lastErrorToResult(GetLastError());
    }

    return Result::SUCCESS;
}

#endif // CO_PLATFORM_WINDOWS
