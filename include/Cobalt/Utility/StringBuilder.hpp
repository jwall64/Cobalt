#pragma once

#include <Cobalt/Core/Result.hpp>
#include <Cobalt/Core/String.hpp>
#include <Cobalt/Core/Stream.hpp>
#include <Cobalt/Platform/Allocator.hpp>

#include <utility>

namespace co {

class CO_API StringBuilder {
public:

    StringBuilder(LinearAllocator allocator) noexcept :
        _mLastResult(Result::SUCCESS),
        _mLength(0),
        _mBegin(allocator.index()),
        _mAllocator(allocator)
    { }


    template<typename T>
    StringBuilder& append(T&& value) noexcept {
        appendChecked(std::forward<T>(value));
        return *this;
    }

    StringBuilder& replace(char oldValue, StringView newValue, usize startIndex = 0) noexcept {
        replaceChecked(oldValue, newValue, startIndex);
        return *this;
    }

    Result replaceChecked(char oldValue, StringView newValue, usize startIndex = 0) noexcept;


    template<typename T>
    Result appendChecked(T&& value) noexcept {
        if(!_mLastResult.success()) {
            return _mLastResult;
        }
        if(_mLength == 0) {
            _mBegin = _mAllocator.index();
        }
        _mLastResult = write(std::forward<T>(value), _mAllocator.writer());
        _mLength = _mAllocator.index() - _mBegin;
        return _mLastResult;
    }

    Result build(StringView* outString) noexcept {
        if(!_mLastResult.success()) {
            return _mLastResult;
        }

        char* ptr = static_cast<char*>(_mAllocator.begin()) + _mBegin;
        *outString = StringView(ptr, _mLength);

        return Result::SUCCESS;
    }


    Result buildNullTerminated(StringView* outString) noexcept {

        if(!_mLastResult.success()) {
            return _mLastResult;
        }
        Result res = _mAllocator.write("\0", 1);
        if(res.error()) {
            _mLastResult = res;
            CO_CHECK(res);
        }

        char* ptr = static_cast<char*>(_mAllocator.begin()) + _mBegin;
        *outString = StringView(ptr, _mLength, true);

        return Result::SUCCESS;
    }

    Result retain(usize index, usize length) noexcept {
        if(!_mLastResult.success()) {
            return _mLastResult;
        }
        if(index > _mLength || length > _mLength - index) return co::Result::INVALID_ARGUMENT;
        if(_mLength == 0) return co::Result::SUCCESS;

        char* ptr = static_cast<char*>(_mAllocator.begin()) + _mBegin;
        if(length > 0 && index > 0) {
            memmove(ptr, ptr + index, length);
        }

        Result res = _mAllocator.popToPtr(ptr + length);
        if(res.error()) {
            _mLastResult = res;
            CO_CHECK(res);
        }
        _mLength = length;

        return co::Result::SUCCESS;
    }


    Result retainLast(usize length) noexcept {
        if(length > _mLength) return co::Result::INVALID_ARGUMENT;
        return retain(_mLength - length, length);
    }


    operator Writer() noexcept {
        return writer();
    }

    Writer writer() noexcept {
        return Writer {
            .impl = this,
            .pfnWrite = _write
        };       
    }

    inline const LinearAllocator* allocator() const noexcept {
        return &_mAllocator;
    }

    inline usize length() const noexcept { return _mLength; }

    static inline bool isStringBuilderWriter(Writer writer) noexcept {
        return writer.pfnWrite == _write;
    }

    static inline Result nullTerminate(StringView string, StringView* outString, AllocationFrame* frame) noexcept {
        return StringBuilder(frame->asAllocator()).append(string).buildNullTerminated(outString);
    }

private:
    Result _mLastResult;
    usize _mLength;
    usize _mBegin;
    LinearAllocator _mAllocator;

    inline static Result _write(void* impl, const void* data, usize length, usize* bytesWritten) noexcept {
        StringBuilder* builder = static_cast<StringBuilder*>(impl);
        CO_CHECK(builder->appendChecked(StringView(static_cast<const char*>(data), length)));
        if(bytesWritten) *bytesWritten = length;
        return Result::SUCCESS;
    }

};

} // namespace co
