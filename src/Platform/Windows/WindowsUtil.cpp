#include <Cobalt/Platform/PlatformDefines.hpp>
#ifdef CO_PLATFORM_WINDOWS

#include "WindowsUtil.hpp"

#include <Cobalt/Core/Math.hpp>

co::Result co::win::writeHandle(void* impl, const void* data, usize length, usize* bytesWritten) noexcept {

    HANDLE h = impl;

    if(h == nullptr) {
        if(bytesWritten) {
            *bytesWritten = length;
        }
        return co::Result::SUCCESS;
    }

    DWORD toWrite = static_cast<DWORD>(min(length, static_cast<usize>(0xFFFFFFFF)));
    DWORD written = 0;

    if(!WriteFile(h, data, toWrite, &written, nullptr)) {
        if(bytesWritten) {
            *bytesWritten = 0;
        }
        return Result::IO_ERROR;
    }
    if(bytesWritten) {
        *bytesWritten = static_cast<usize>(written);
    }
    return co::Result::SUCCESS;
}

co::Result co::win::readHandle(void* impl, void* data, usize length, usize* bytesRead) noexcept {

    HANDLE h = impl;

    if(h == nullptr) {
        if(bytesRead) {
            *bytesRead = 0;
        }
        return co::Result::END_OF_STREAM;
    }

    DWORD toRead = static_cast<DWORD>(min(length, static_cast<usize>(0xFFFFFFFF)));
    DWORD read = 0;

    if(!ReadFile(h, data, toRead, &read, nullptr)) {
        if(bytesRead) {
            *bytesRead = 0;
        }
        DWORD err = GetLastError();
        if(err == ERROR_BROKEN_PIPE || err == ERROR_HANDLE_EOF) {
            return Result::END_OF_STREAM;
        }
        return Result::IO_ERROR;
    }
    if(bytesRead) {
        *bytesRead = static_cast<usize>(read);
    }
    if(read == 0) {
        return Result::END_OF_STREAM;
    }
    return Result::SUCCESS;
}

#endif
