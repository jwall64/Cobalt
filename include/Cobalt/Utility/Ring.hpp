#pragma once

#include <Cobalt/Core/Types.hpp>
#include <Cobalt/Core/Result.hpp>

#include <utility>
#include <memory>
#include <new>

namespace co {


class CO_API RingBuffer {
public:

    RingBuffer() noexcept = default;
    ~RingBuffer() noexcept;

    Result write(const void* data, usize dataLength, usize* bytesWritten) noexcept;
    Result read(void* buffer, usize bufferLength, usize* bytesRead) noexcept;
    Result peek(void* buffer, usize bufferLength, usize* bytesRead) const noexcept;

    Result overwrite(const void* data, usize dataLength) noexcept;

    inline void rewind() noexcept {
        _mReaderIndex = _mStart;
        _mCount = _mStored;
    }

    static Result create(void* buffer, usize length, RingBuffer* out) noexcept;

private:

    Result _peek(void* buffer, usize bufferLength, usize* bytesRead, usize* newReaderIndex) const noexcept;

    u8* _pBuffer = nullptr;
    usize _mLength = 0;

    usize _mStart = 0;
    usize _mWriterIndex = 0;
    usize _mReaderIndex = 0;
    usize _mCount = 0;
    usize _mStored = 0;

    template<typename T, usize Length>
    friend class Ring;

};



template<typename T, usize Length>
class Ring {
public:

    static_assert(Length > 0, "Ring length must be greater than zero");

    bool bOverwrite = false;

    explicit Ring(bool overwrite = false) noexcept : bOverwrite(overwrite) {
        RingBuffer::create(_mBuffer, sizeof(T) * Length, &_mRingBuffer);
    }

    ~Ring() noexcept {
        while(_mRingBuffer._mCount >= sizeof(T)) {
            T* elem = std::launder(reinterpret_cast<T*>(_mRingBuffer._pBuffer + _mRingBuffer._mReaderIndex));
            std::destroy_at(elem);
            _mRingBuffer._mReaderIndex = (_mRingBuffer._mReaderIndex + sizeof(T)) % _mRingBuffer._mLength;
            _mRingBuffer._mCount -= sizeof(T);
        }
    }

    Ring(const Ring&) = delete;
    Ring& operator=(const Ring&) = delete;
    Ring(Ring&&) = delete;
    Ring& operator=(Ring&&) = delete;

    Result push(const T& value) noexcept {
        T* loc = nullptr;
        CO_CHECK(_alloc(bOverwrite, &loc));
        new(loc) T(value);
        return co::Result::SUCCESS;
    }
    Result push(T&& value) noexcept {
        T* loc = nullptr;
        CO_CHECK(_alloc(bOverwrite, &loc));
        new(loc) T(std::move(value));
        return co::Result::SUCCESS;
    }
    
    template<typename... Args>
    Result emplace(Args&&... args) noexcept {
        T* loc = nullptr;
        CO_CHECK(_alloc(bOverwrite, &loc));
        new(loc) T(std::forward<Args>(args)...);
        return co::Result::SUCCESS;
    }

    Result peek(const T** value) const noexcept {
        if(!value) {
            return co::Result::INVALID_ARGUMENT;
        }
        if(_mRingBuffer._mCount < sizeof(T)) {
            return co::Result::NOT_FOUND;
        }

        *value = std::launder(reinterpret_cast<const T*>(_mRingBuffer._pBuffer + _mRingBuffer._mReaderIndex));
        return co::Result::SUCCESS;
    }

    Result pop(T* value) noexcept {
        if(!value) {
            return co::Result::INVALID_ARGUMENT;
        }
        if(_mRingBuffer._mCount < sizeof(T)) {
            return co::Result::NOT_FOUND;
        }

        T* elem = std::launder(reinterpret_cast<T*>(_mRingBuffer._pBuffer + _mRingBuffer._mReaderIndex));
        *value = std::move(*elem);
        std::destroy_at(elem);
        _mRingBuffer._mReaderIndex = (_mRingBuffer._mReaderIndex + sizeof(T)) % _mRingBuffer._mLength;
        _mRingBuffer._mCount -= sizeof(T);
        return co::Result::SUCCESS;
    }

private:

    Result _alloc(bool overwrite, T** location) noexcept {
        if(_mRingBuffer._mCount >= _mRingBuffer._mLength) {
            if(!overwrite) {
                return co::Result::OUT_OF_SPACE;
            }
            T* evicted = std::launder(reinterpret_cast<T*>(_mRingBuffer._pBuffer + _mRingBuffer._mReaderIndex));
            std::destroy_at(evicted);
            _mRingBuffer._mReaderIndex = (_mRingBuffer._mReaderIndex + sizeof(T)) % _mRingBuffer._mLength;
            _mRingBuffer._mCount -= sizeof(T);
        }

        usize writeIndex = _mRingBuffer._mWriterIndex;
        _mRingBuffer._mWriterIndex = (_mRingBuffer._mWriterIndex + sizeof(T)) % _mRingBuffer._mLength;
        _mRingBuffer._mCount += sizeof(T);

        if(_mRingBuffer._mStored + sizeof(T) <= _mRingBuffer._mLength) {
            _mRingBuffer._mStored += sizeof(T);
        } else {
            _mRingBuffer._mStored = _mRingBuffer._mLength;
            _mRingBuffer._mStart = _mRingBuffer._mWriterIndex;
        }

        *location = reinterpret_cast<T*>(_mRingBuffer._pBuffer + writeIndex);
        return co::Result::SUCCESS;
    }

    alignas(T) u8 _mBuffer[sizeof(T) * Length]{};
    RingBuffer _mRingBuffer;

};

}
