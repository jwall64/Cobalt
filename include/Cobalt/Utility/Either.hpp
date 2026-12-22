#pragma once

#include <Cobalt/Core/Types.hpp>
#include <Cobalt/Core/Math.hpp>
#include <Cobalt/Core/Assert.hpp>

#include <type_traits>
#include <utility>
#include <memory>
#include <new>

namespace co {

template<typename L, typename R>
class Either {
public:


    constexpr Either() noexcept requires std::is_trivially_constructible_v<L> :
        _mValue{},
        _bLeft(true)
    { 
        std::construct_at(reinterpret_cast<L*>(_mValue));
    }


    constexpr Either(const L& value) noexcept :
        _mValue{},
        _bLeft(true)
    { 
        std::construct_at(reinterpret_cast<L*>(_mValue), value);
    }
    
    constexpr Either(const R& value) noexcept :
        _mValue{},
        _bLeft(false)
    {
        std::construct_at(reinterpret_cast<R*>(_mValue), value);
    }
    

    constexpr Either(L&& value) noexcept :
        _mValue{},
        _bLeft(true)
    { 
        std::construct_at(reinterpret_cast<L*>(_mValue), std::move(value));
    }

    constexpr Either(R&& value) noexcept :
        _mValue{},
        _bLeft(false)
    {
        std::construct_at(reinterpret_cast<R*>(_mValue), std::move(value));
    }


    constexpr Either(const Either& other) noexcept :
        _mValue{},
        _bLeft(other._bLeft)
    {
        if(_bLeft) {
            std::construct_at(reinterpret_cast<L*>(_mValue), *other.left());
        } else {
            std::construct_at(reinterpret_cast<R*>(_mValue), *other.right());
        }
    }


    constexpr Either(Either&& other) noexcept :
        _mValue{},
        _bLeft(other._bLeft)
    {
        if(_bLeft) {
            std::construct_at(reinterpret_cast<L*>(_mValue), std::move(*other.left()));
        } else {
            std::construct_at(reinterpret_cast<R*>(_mValue), std::move(*other.right()));
        }
    }


    constexpr ~Either() noexcept {
        _reset();
    }


    constexpr Either& operator=(const Either& other) noexcept {
        if(this == &other) return *this;
        _reset();

        _bLeft = other._bLeft;
        if(_bLeft) {
            std::construct_at(reinterpret_cast<L*>(_mValue), *other.left());
        } else {
            std::construct_at(reinterpret_cast<R*>(_mValue), *other.right());
        }

        return *this;
    }


    constexpr Either& operator=(Either&& other) noexcept {
        if(this == &other) return *this;
        _reset();

        _bLeft = other._bLeft;
        if(_bLeft) {
            std::construct_at(reinterpret_cast<L*>(_mValue), std::move(*other.left()));
        } else {
            std::construct_at(reinterpret_cast<R*>(_mValue), std::move(*other.right()));
        }

        return *this;
    }

    constexpr Either& operator=(const L& value) noexcept {
        if(_bLeft && std::addressof(value) == left()) return *this;
        _reset();
        _bLeft = true;
        std::construct_at(reinterpret_cast<L*>(_mValue), value);
        return *this;
    }
    

    constexpr Either& operator=(L&& value) noexcept {
        if(_bLeft && std::addressof(value) == left()) return *this;
        _reset();
        _bLeft = true;
        std::construct_at(reinterpret_cast<L*>(_mValue), std::move(value));
        return *this;
    }

    constexpr Either& operator=(const R& value) noexcept {
        if(!_bLeft && std::addressof(value) == right()) return *this;
        _reset();
        _bLeft = false;
        std::construct_at(reinterpret_cast<R*>(_mValue), value);
        return *this;
    }
    

    constexpr Either& operator=(R&& value) noexcept {
        if(!_bLeft && std::addressof(value) == right()) return *this;
        _reset();
        _bLeft = false;
        std::construct_at(reinterpret_cast<R*>(_mValue), std::move(value));
        return *this;
    }


    constexpr bool hasLeft() const noexcept {
        return _bLeft;
    }

    constexpr bool hasRight() const noexcept {
        return !_bLeft;
    }

    constexpr L* left() noexcept {
        if(!_bLeft) return nullptr;
        return std::launder(reinterpret_cast<L*>(_mValue));
    }

    constexpr const L* left() const noexcept {
        if(!_bLeft) return nullptr;
        return std::launder(reinterpret_cast<const L*>(_mValue));
    }

    constexpr R* right() noexcept {
        if(_bLeft) return nullptr;
        return std::launder(reinterpret_cast<R*>(_mValue));
    }

    constexpr const R* right() const noexcept {
        if(_bLeft) return nullptr;
        return std::launder(reinterpret_cast<const R*>(_mValue));
    }

private:
    constexpr void _reset() noexcept {
        if(_bLeft) {
            std::destroy_at(left());
        } else {
            std::destroy_at(right());
        }
    }

    alignas(L) alignas(R) u8 _mValue[co::max(sizeof(L), sizeof(R))];
    bool _bLeft;
};

}
