#pragma once

#include <limits>
namespace co {


template<typename T, typename O>
constexpr T min(T v1, O v2) noexcept {
    if(v1 <= static_cast<T>(v2)) return v1;
    return static_cast<T>(v2);
}


template<typename T, typename O>
constexpr T max(T v1, O v2) noexcept {
    if(v1 >= static_cast<T>(v2)) return v1;
    return static_cast<T>(v2);
}


template<typename T, typename Min, typename Max>
constexpr T clamp(T v, Min min, Max max) noexcept {
    if(v >= static_cast<T>(max)) return static_cast<T>(max);
    if(v <= static_cast<T>(min)) return static_cast<T>(min);
    return v;
}


template<typename T, typename A>
constexpr T alignDown(T value, A alignment) noexcept {
    return (value / static_cast<T>(alignment)) * static_cast<T>(alignment);
}


template<typename T, typename A>
constexpr T alignUp(T value, A alignment) noexcept {
    return ((value + static_cast<T>(alignment) - 1) / static_cast<T>(alignment)) * static_cast<T>(alignment);
}


template<typename T>
inline T abs(T value) noexcept {
    if(value >= 0) return value;
    if(value == std::numeric_limits<T>::min()) {
        return std::numeric_limits<T>::max();
    }
    return value * -1;
}

template<typename I, typename T>
inline I ceil(T value) noexcept {
    I whole = static_cast<I>(value);
    return whole + (value > static_cast<T>(whole));
}

template<typename I, typename T>
inline I floor(T value) noexcept {
    I whole = static_cast<I>(value);
    return whole - (value < static_cast<T>(whole));
}


template<typename T>
constexpr T gcd(T a, T b) noexcept {
    while (b != 0) {
        T temp = b;
        b = a % b;
        a = temp;
    }
    return a;
}


template<typename T>
T lcm(T a, T b) {
    if (a == 0 || b == 0) return 0;
    return abs(a / gcd(a, b)) * abs(b);
}


template<typename T>
T floorDiv(T dividend, T divisor) noexcept {
    T quotient = dividend / divisor;
    T remainder = dividend % divisor;
    if(remainder != 0 && ((dividend < 0) != (divisor < 0))) {
        quotient--;
    }
    return quotient;
}


template<typename T>
inline T floorMod(T dividend, T divisor) noexcept {
    T remainder = dividend % divisor;
    if(remainder != 0 && ((dividend < 0) != (divisor < 0))) {
        remainder += divisor;
    }
    return remainder;
}



}
