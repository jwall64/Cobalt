#include <Cobalt/Platform/PlatformDefines.hpp>
#ifdef CO_PLATFORM_LINUX

#include <Cobalt/Core/Result.hpp>
#include <Cobalt/Platform/Pipe.hpp>
  
#include "LinuxUtil.hpp"

#include <unistd.h>

void co::Pipe::close() noexcept {
    if(_mReadEndHandle) {
        ::close(_mReadEndHandle);
        _mReadEndHandle = 0;
    }
    if(_mWriteEndHandle) {
        ::close(_mWriteEndHandle);
        _mWriteEndHandle = 0;
    }
}

void co::Pipe::closeWriter() noexcept {
    if(_mWriteEndHandle) {
        ::close(_mWriteEndHandle);
        _mWriteEndHandle = 0;
    }
}

co::Reader co::Pipe::reader() noexcept {
    return Reader {
        .impl = reinterpret_cast<void*>(static_cast<intptr_t>(_mReadEndHandle)),
        .pfnRead = linux::readFd
    };
}

co::Writer co::Pipe::writer() noexcept {
    return Writer {
        .impl = reinterpret_cast<void*>(static_cast<intptr_t>(_mWriteEndHandle)),
        .pfnWrite = linux::writeFd
    };
}

co::Result co::Pipe::create(co::Pipe* outPipe) noexcept {
    if(outPipe == nullptr) {
        return co::Result::INVALID_ARGUMENT;
    }

    int fds[2]{};
    int rc = ::pipe(fds);

    if(rc < 0) {
        return co::Result::IO_ERROR;
    }

    outPipe->close();
    outPipe->_mReadEndHandle = fds[0];
    outPipe->_mWriteEndHandle = fds[1];

    return co::Result::SUCCESS;
}


#endif
