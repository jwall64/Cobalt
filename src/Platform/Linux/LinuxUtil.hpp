#pragma once

#include <Cobalt/Core/Result.hpp>
#include <Cobalt/Core/Stream.hpp>

#include <unistd.h>

namespace co::linux {

co::Result writeFd(void* impl, const void* data, usize length, usize* bytesWritten) noexcept ;
co::Result readFd(void* impl, void* data, usize length, usize* bytesRead) noexcept ;

inline co::Writer fdWriter(int fd) {
    return co::Writer {
        .impl = reinterpret_cast<void*>(static_cast<intptr_t>(fd)),
        .pfnWrite = co::linux::writeFd
    };
}

}
