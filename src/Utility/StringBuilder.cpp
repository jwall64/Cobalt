#include <Cobalt/Utility/StringBuilder.hpp>

co::Result co::StringBuilder::replaceChecked(char oldValue, StringView newValue, usize startIndex) noexcept {
        
    if(!_mLastResult.success()) {
        return _mLastResult;
    }
    if(_mLength == 0 || startIndex >= _mLength) {
        return co::Result::SUCCESS;
    }

    char* stringData = static_cast<char*>(_mAllocator.begin()) + _mBegin;
    usize stringLength = _mLength;

    usize occurrances = 0;
    for(usize i = startIndex ; i < stringLength; i++) {
        char c = stringData[i];
        if(c == oldValue) {
            occurrances++;
        }
    }

    if(occurrances == 0) {
        return co::Result::SUCCESS;
    }

    usize newLen = newValue.length();
    if(newLen == 0) {
        usize writeIndex = startIndex;
        for(usize readIndex = startIndex; readIndex < stringLength; readIndex++) {
            char c = stringData[readIndex];
            if(c != oldValue) {
                stringData[writeIndex++] = c;
            }
        }
        Result res = _mAllocator.popToPtr(stringData + writeIndex);
        if(res.error()) {
            _mLastResult = res;
            CO_CHECK(res);
        }
        _mLength = writeIndex;
        return Result::SUCCESS;
    }

    usize outStringLength = stringLength + (occurrances * (newLen - 1));

    if(outStringLength > stringLength) {
        usize diff = outStringLength - stringLength;
        void* _unused;
        Result res = _mAllocator.push(&_unused, diff);
        if(res.error()) {
            _mLastResult = res;
            CO_CHECK(res);
        }

        for(usize i = startIndex; i < outStringLength; i++) {
            char c = stringData[i];
            if(c == oldValue) {
                memmove(stringData + i + newLen, stringData + i + 1, stringLength - i - 1);
                memcpy(stringData + i, newValue.data(), newLen);
                i += newLen - 1;
                stringLength += newLen - 1;
            } else {
                stringData[i] = c;
            }
        }

    } else {
        for(usize i = startIndex; i < stringLength; i++) {
            char c = stringData[i];
            if(c == oldValue) {
                stringData[i] = newValue.data()[0];
            }
        }
    }

    _mLength = outStringLength;

    return Result::SUCCESS;


}
