#pragma once

#include <Cobalt/Core/Types.hpp>

namespace co { 

class Random {
public:

    constexpr u64 next() noexcept {
        static constexpr u64 a = 2862933555777941757ULL;
        static constexpr u64 c = 3037000493ULL;
        _mState = (a * _mState + c);
        return _mState;
    }
    constexpr void seed(u64 seed) noexcept { 
        _mState = seed;
    }

private:

    u64 _mState = 0;
};


}
