#include <Cobalt/Platform/PlatformDefines.hpp>
#ifdef CO_PLATFORM_WINDOWS

#include "WindowsUtil.hpp"

#include <Cobalt/Platform/Logging.hpp>


void co::printStdout(StringView data) noexcept {
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    if(h == nullptr || h == INVALID_HANDLE_VALUE) {
        return;
    }

    CO_ASSERT(data.length() <= 0xFFFFFFFF);

    DWORD remaining = static_cast<DWORD>(data.length());
    DWORD written = 0;
    while(remaining > 0) {
        DWORD justWritten = 0;
        if(!WriteFile(h, data.data() + written, remaining, &justWritten, nullptr)) {
            return;
        }
        if(justWritten == 0) {
            return;
        }
        written += justWritten;
        remaining -= justWritten;
    }
}

void co::printStderr(StringView data) noexcept {

    HANDLE h = GetStdHandle(STD_ERROR_HANDLE);
    if(h == nullptr || h == INVALID_HANDLE_VALUE) {
        return;
    }

    CO_ASSERT(data.length() <= 0xFFFFFFFF);

    DWORD remaining = static_cast<DWORD>(data.length());
    DWORD written = 0;
    while(remaining > 0) {
        DWORD justWritten = 0;
        if(!WriteFile(h, data.data() + written, remaining, &justWritten, nullptr)) {
            return;
        }
        if(justWritten == 0) {
            return;
        }
        written += justWritten;
        remaining -= justWritten;
    }
}

co::Writer co::stdoutWriter() noexcept {
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    if(h == nullptr || h == INVALID_HANDLE_VALUE) {
        return NullStream();
    }
    return co::win::handleWriter(h); 
}

co::Writer co::stderrWriter() noexcept {
    HANDLE h = GetStdHandle(STD_ERROR_HANDLE);
    if(h == nullptr || h == INVALID_HANDLE_VALUE) {
        return NullStream();
    }
    return co::win::handleWriter(h); 
}

#endif  // CO_PLATFORM_WINDOWS
