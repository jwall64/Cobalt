#pragma once

#include <Cobalt/Core/Span.hpp>
#include <Cobalt/Utility/FunctionRef.hpp>

#include <type_traits>
#include <utility>

namespace co {

template<typename T>
void quicksort(Span<T> values, std::type_identity_t<FunctionRef<i32(const T&, const T&)>> compareFunc = [](const T& t1, const T& t2) noexcept { return t1 < t2; }) noexcept {

    if(values.length() <= 1) return;

    T& pivot = values[values.length() - 1];
    usize i = 0;

    for(usize j = 0; j < values.length() - 1; j++) {
        if(compareFunc(values[j], pivot)) {
            std::swap(values[i], values[j]);
            i++;
        }
    }

    std::swap(values[i], values[values.length() - 1]);
    usize pivotIndex = i;

    quicksort(values.slice(0, pivotIndex), compareFunc);
    quicksort(values.slice(pivotIndex + 1), compareFunc);
}

}
