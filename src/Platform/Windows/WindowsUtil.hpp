#pragma once

#include <Cobalt/Platform/WindowsApi.hpp>

#include <Cobalt/Core/Result.hpp>
#include <Cobalt/Core/Stream.hpp>

namespace co::win {
	
Result writeHandle(void* impl, const void* data, usize length, usize* bytesWritten) noexcept;
Result readHandle(void* impl, void* data, usize length, usize* bytesRead) noexcept;

inline co::Writer handleWriter(HANDLE h) {
    return co::Writer{
        .impl = h,
        .pfnWrite = co::win::writeHandle
    };
}

}
