#pragma once

#include <Cobalt/Core/Types.hpp>
#include <Cobalt/Core/Assert.hpp>
#include <Cobalt/Core/Math.hpp>


namespace co {

template<typename T>
class Span {
public:

    constexpr Span() noexcept :
        _pData(nullptr),
        _mLength(0)
    { }

    constexpr Span(const Span& other) noexcept = default;

    constexpr Span(T* data, usize length) noexcept :
        _pData(data),
        _mLength(length)
    { }

    constexpr Span& operator=(const Span&) noexcept = default;

    constexpr operator Span<const T>() const noexcept {
        return Span<const T>(_pData, _mLength);
    }

    constexpr T& operator[](usize index) noexcept {
        CO_ASSERT(index < _mLength);
        return _pData[index];
    }

    constexpr const T& operator[](usize index) const noexcept {
        CO_ASSERT(index < _mLength);
        return _pData[index];
    }

    constexpr T* data() noexcept { return _pData; }
    constexpr const T* data() const noexcept { return _pData; }
    constexpr usize length() const noexcept { return _mLength; }

    constexpr T* begin() noexcept { return _pData; }
    constexpr T* end() noexcept { return _pData + _mLength; }

    constexpr const T* begin() const noexcept { return _pData; }
    constexpr const T* end() const noexcept { return _pData + _mLength; }

    constexpr Span slice(usize start) const noexcept {
        if(start > this->_mLength) return {};
        return Span(_pData + start, _mLength - start);
    }

    constexpr Span slice(usize start, usize length) const noexcept {
        if(start > this->_mLength) return {};
        return Span(_pData + start, min(length, _mLength - start));
    }
    
    constexpr Span head(usize amount) const noexcept {
        if(amount >= _mLength) return *this;
        return Span(_pData, amount);
    }

    constexpr Span tail(usize amount) const noexcept {
        if(amount >= _mLength) return *this;
        return Span(_pData + _mLength - amount, amount);
    }

    constexpr bool contains(const T& value) const noexcept {
        for(usize i = 0 ; i < _mLength ; i++) {
            if(_pData[i] == value) return true;
        }
        return false;
    }

    template<typename R>
    constexpr Span<R> reinterpret() {
        usize maxLength = SIZE_MAX / sizeof(T);
        CO_ASSERT(_mLength < maxLength);
        usize lengthInBytes = _mLength * sizeof(T);
        usize newLength = lengthInBytes / sizeof(R);
        return Span<R>(reinterpret_cast<R*>(_pData), newLength);
    }

private:
    T* _pData;
    usize _mLength;
};

template<typename T>
using ConstSpan = Span<const T>;


}
