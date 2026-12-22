#include <Cobalt/Platform/PlatformDefines.hpp>
#ifdef CO_PLATFORM_WINDOWS

#include <Cobalt/Core/Result.hpp>
#include <Cobalt/Platform/Pipe.hpp>

#include "WindowsUtil.hpp"

void co::Pipe::close() noexcept {
    if(_mReadEndHandle) {
        CloseHandle(_mReadEndHandle);
        _mReadEndHandle = nullptr;
    }
    if(_mWriteEndHandle) {
        CloseHandle(_mWriteEndHandle);
        _mWriteEndHandle = nullptr;
    }
}

void co::Pipe::closeWriter() noexcept {
    if(_mWriteEndHandle) {
        CloseHandle(_mWriteEndHandle);
        _mWriteEndHandle = nullptr;
    }
}

co::Reader co::Pipe::reader() noexcept {
    return Reader{
        .impl = _mReadEndHandle,
        .pfnRead = win::readHandle
    };
}

co::Writer co::Pipe::writer() noexcept {
    return Writer{
        .impl = _mWriteEndHandle,
        .pfnWrite = win::writeHandle
    };
}

co::Result co::Pipe::create(co::Pipe* outPipe) noexcept {
    if(outPipe == nullptr) {
        return co::Result::INVALID_ARGUMENT;
    }

    outPipe->close();

    if(!CreatePipe(&outPipe->_mReadEndHandle, &outPipe->_mWriteEndHandle, nullptr, 0)) {
        return Result::IO_ERROR;
    }

    return Result::SUCCESS;
}


#endif
