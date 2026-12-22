#include <Cobalt/Utility/Ring.hpp>

#include <Cobalt/Core/Types.hpp>
#include <Cobalt/Core/Math.hpp>
#include <Cobalt/Platform/Logging.hpp>

#include <cstring>

co::RingBuffer::~RingBuffer() noexcept {
    _pBuffer = nullptr;
    _mLength = 0;
    _mStart = 0;
    _mReaderIndex = 0;
    _mWriterIndex = 0;
    _mCount = 0;
    _mStored = 0;
}

co::Result co::RingBuffer::write(const void* data, usize dataLength, usize* bytesWritten) noexcept {
    if(!_pBuffer || _mLength == 0) {
        return co::Result::UNINITIALIZED;
    }
    if(dataLength > 0 && !data) {
        return co::Result::INVALID_ARGUMENT;
    }

    usize writable = _mLength - _mCount;
    usize toWrite = co::min(dataLength, writable);

    if(toWrite > 0) {
        usize firstChunk = co::min(toWrite, _mLength - _mWriterIndex);
        memcpy(_pBuffer + _mWriterIndex, data, firstChunk);

        usize secondChunk = toWrite - firstChunk;
        if(secondChunk > 0) {
            memcpy(_pBuffer, static_cast<const u8*>(data) + firstChunk, secondChunk);
        }

        _mWriterIndex = (_mWriterIndex + toWrite) % _mLength;
        _mCount += toWrite;

        if(_mStored + toWrite <= _mLength) {
            _mStored += toWrite;
        } else {
            _mStored = _mLength;
            _mStart = _mWriterIndex;
        }
    }

    if(bytesWritten) *bytesWritten = toWrite;
    return co::Result::SUCCESS;
}

co::Result co::RingBuffer::read(void* buffer, usize bufferLength, usize* bytesRead) noexcept {
    usize actualRead = 0;
    CO_CHECK(_peek(buffer, bufferLength, &actualRead, &_mReaderIndex));
    _mCount -= actualRead;
    if(bytesRead) *bytesRead = actualRead;
    return co::Result::SUCCESS;
}

co::Result co::RingBuffer::peek(void* buffer, usize bufferLength, usize* bytesRead) const noexcept {
    return _peek(buffer, bufferLength, bytesRead, nullptr);
}

co::Result co::RingBuffer::_peek(void* buffer, usize bufferLength, usize* bytesRead, usize* newReaderIndex) const noexcept {
    if(!_pBuffer || _mLength == 0) {
        return co::Result::UNINITIALIZED;
    }
    if(bufferLength > 0 && !buffer) {
        return co::Result::INVALID_ARGUMENT;
    }

    usize toRead = co::min(_mCount, bufferLength);
    if(toRead > 0) {
        usize firstChunk = co::min(toRead, _mLength - _mReaderIndex);
        memcpy(buffer, _pBuffer + _mReaderIndex, firstChunk);

        usize secondChunk = toRead - firstChunk;
        if(secondChunk > 0) {
            memcpy(static_cast<u8*>(buffer) + firstChunk, _pBuffer, secondChunk);
        }
    }

    if(bytesRead) *bytesRead = toRead;
    if(newReaderIndex) *newReaderIndex = (_mReaderIndex + toRead) % _mLength;
    return co::Result::SUCCESS;
}

co::Result co::RingBuffer::overwrite(const void* data, usize dataLength) noexcept {
    if(!_pBuffer || _mLength == 0) {
        return co::Result::UNINITIALIZED;
    }
    if(dataLength > 0 && !data) {
        return co::Result::INVALID_ARGUMENT;
    }
    if(dataLength == 0) {
        return co::Result::SUCCESS;
    }

    usize toWrite = co::min(dataLength, _mLength);
    const u8* src = static_cast<const u8*>(data) + (dataLength - toWrite);

    usize firstChunk = co::min(toWrite, _mLength - _mWriterIndex);
    memcpy(_pBuffer + _mWriterIndex, src, firstChunk);

    usize secondChunk = toWrite - firstChunk;
    if(secondChunk > 0) {
        memcpy(_pBuffer, src + firstChunk, secondChunk);
    }

    _mWriterIndex = (_mWriterIndex + toWrite) % _mLength;

    if(toWrite == _mLength) {
        _mReaderIndex = _mWriterIndex;
        _mCount = _mLength;
        _mStart = _mWriterIndex;
        _mStored = _mLength;
    } else {
        usize freeSpace = _mLength - _mCount;
        if(toWrite > freeSpace) {
            usize evicted = toWrite - freeSpace;
            _mReaderIndex = (_mReaderIndex + evicted) % _mLength;
            _mCount = _mLength;
        } else {
            _mCount += toWrite;
        }

        usize freeStored = _mLength - _mStored;
        if(toWrite > freeStored) {
            _mStart = _mWriterIndex;
            _mStored = _mLength;
        } else {
            _mStored += toWrite;
        }
    }

    return co::Result::SUCCESS;
}

co::Result co::RingBuffer::create(void* buffer, usize length, co::RingBuffer* out) noexcept {
    if(!out || !buffer || length == 0) {
        return co::Result::INVALID_ARGUMENT;
    }

    out->_pBuffer = static_cast<u8*>(buffer);
    out->_mLength = length;

    out->_mStart = 0;
    out->_mWriterIndex = 0;
    out->_mReaderIndex = 0;
    out->_mCount = 0;
    out->_mStored = 0;

    return co::Result::SUCCESS;
}
