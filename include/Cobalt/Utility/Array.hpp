#pragma once

#include <Cobalt/Core/Types.hpp>
#include <Cobalt/Core/Span.hpp>

namespace co {

/**
 * \brief A simple implementation of a fixed-size array.
 * \tparam T The type of the elements in the array.
 * \tparam Length The number of elements in the array.
 */
template<typename T, usize Length>
struct Array {

    T data[Length];


    constexpr usize size() const noexcept { return Length; }

    constexpr const T& operator[](usize index) const noexcept { return data[index]; }
    constexpr T& operator[](usize index) noexcept { return data[index]; }


    constexpr operator Span<T>() noexcept {
        return Span<T> { data, Length };
    }
    constexpr operator ConstSpan<T>() const noexcept {
        return ConstSpan<T> { data, Length };
    }

    constexpr Span<T> span() noexcept {
        return Span<T> { data, Length };
    }

    constexpr ConstSpan<T> span() const noexcept {
        return ConstSpan<T> { data, Length };
    }

    constexpr ConstSpan<T> constSpan() const noexcept {
        return ConstSpan<T> { data, Length };
    }


    constexpr T* begin() noexcept { return data; }
    constexpr T* end() noexcept { return data + Length; }


    constexpr const T* begin() const noexcept { return data; }
    constexpr const T* end() const noexcept { return data + Length; }


    constexpr bool contains(const T& value) const noexcept { 
        return span().contains(value); 
    }
};

template<typename T, typename... Rest>
Array(T, Rest...) -> Array<T, 1 + sizeof...(Rest)>;

}
