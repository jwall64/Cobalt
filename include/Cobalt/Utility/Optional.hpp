#pragma once

#include <Cobalt/Core/Types.hpp>
#include <Cobalt/Core/Assert.hpp>
#include <Cobalt/Utility/FunctionRef.hpp>

#include <utility>
#include <memory>
#include <new>

namespace co {


template<typename T>
class Optional {
public:


    constexpr Optional() noexcept :
        _mValue{},
        _mHasValue(false)
    { }


    constexpr Optional(const T& value) :
        _mValue{},
        _mHasValue(true)
    {
        std::construct_at(reinterpret_cast<T*>(_mValue), value);
    }
    

    constexpr Optional(T&& value) :
        _mValue{},
        _mHasValue(true)
    {
        std::construct_at(reinterpret_cast<T*>(_mValue), std::move(value));
    }


    constexpr Optional(const Optional& other) :
        _mValue{},
        _mHasValue(other._mHasValue)
    {
        if(_mHasValue) {
            std::construct_at(reinterpret_cast<T*>(_mValue), *other._ptr());
        }
    }

    constexpr Optional(Optional&& other) :
        _mValue{},
        _mHasValue(other._mHasValue)
    {
        if(_mHasValue) {
            std::construct_at(reinterpret_cast<T*>(_mValue), std::move(*other._ptr()));
            other._reset();
        }
    }


    constexpr ~Optional() {
        _reset();
    }


    constexpr Optional& operator=(const Optional& other) {
        if(this == &other) return *this;
        _reset();

        _mHasValue = other._mHasValue;
        if(_mHasValue) {
            std::construct_at(reinterpret_cast<T*>(_mValue), *other._ptr());
        }

        return *this;
    }


    constexpr Optional& operator=(Optional&& other) {
        if(this == &other) return *this;
        _reset();

        _mHasValue = other._mHasValue;
        if(_mHasValue) {
            std::construct_at(reinterpret_cast<T*>(_mValue), std::move(*other._ptr()));
            other._reset();
        }

        return *this;
    }


    constexpr Optional& operator=(const T& value) {
        if(_mHasValue && std::addressof(value) == _ptr()) return *this;
        _reset();
        _mHasValue = true;
        std::construct_at(reinterpret_cast<T*>(_mValue), value);
        return *this;
    }
    

    constexpr Optional& operator=(T&& value) {
        if(_mHasValue && std::addressof(value) == _ptr()) return *this;
        _reset();
        _mHasValue = true;
        std::construct_at(reinterpret_cast<T*>(_mValue), std::move(value));
        return *this;
    }


    constexpr bool hasValue() const noexcept {
        return _mHasValue;
    }


    constexpr const T& operator*() const noexcept {
        CO_ASSERT(_mHasValue);
        return *_ptr();
    }

    constexpr T& operator*() noexcept {
        CO_ASSERT(_mHasValue);
        return *_ptr();
    }


    constexpr const T* operator->() const noexcept {
        CO_ASSERT(_mHasValue);
        return _ptr();
    }

    constexpr T* operator->() noexcept {
        CO_ASSERT(_mHasValue);
        return _ptr();
    }


    template<typename O>
    constexpr Optional<O> map(FunctionRef<O(T)> mapper) const {
        if(!_mHasValue) return Optional<O>();
        return Optional<O>(mapper(**this));
    }


    template<typename O>
    constexpr Optional<O> cast() const noexcept {
        if(!_mHasValue) return Optional<O>();
        return Optional<O>(static_cast<O>(**this));
    }

private:
    constexpr T* _ptr() noexcept {
        return std::launder(reinterpret_cast<T*>(_mValue));
    }

    constexpr const T* _ptr() const noexcept {
        return std::launder(reinterpret_cast<const T*>(_mValue));
    }

    constexpr void _reset() noexcept {
        if(_mHasValue) {
            std::destroy_at(_ptr());
            _mHasValue = false;
        }
    }

    alignas(T) u8 _mValue[sizeof(T)];
    bool _mHasValue;
};

}
