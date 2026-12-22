#include <Cobalt/Platform/PlatformDefines.hpp>

#ifdef CO_PLATFORM_WINDOWS

#include <Cobalt/Utility/Random.hpp>

#include "WindowsUtil.hpp"
#include <bcrypt.h>

co::Result co::secureRandom(Span<u8> buffer) noexcept {

    if(buffer.length() == 0 || buffer.length() > 0xFFFFFFFF) return Result::INVALID_ARGUMENT;

    NTSTATUS status = BCryptGenRandom(
        NULL,
        buffer.data(),
        static_cast<ULONG>(buffer.length()),
        BCRYPT_USE_SYSTEM_PREFERRED_RNG
    );

    if(status == STATUS_INVALID_HANDLE) {
        return Result::OS_ERROR;
    }
    if(status == STATUS_INVALID_PARAMETER) {
        return Result::INVALID_ARGUMENT;
    }

    return Result::SUCCESS;
}

#endif
