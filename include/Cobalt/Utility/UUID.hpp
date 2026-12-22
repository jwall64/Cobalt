#pragma once

#include <Cobalt/Core/Types.hpp>
#include <Cobalt/Core/Result.hpp>
#include <Cobalt/Core/Stream.hpp>
#include <Cobalt/Utility/Random.hpp>
#include <Cobalt/Platform/Time.hpp>

namespace co {

struct CO_API UUID {
    u64 msb;
    u64 lsb;

    constexpr u8 version() const noexcept {
        return (msb >> 12) & 0xF;
    }

    constexpr bool operator==(const UUID& other) const noexcept {
        return msb == other.msb && lsb == other.lsb;
    }

    static UUID generateV4() noexcept {
        Random rand{};
        rand.seed(co::getCurrentTime());
        return generateV4(rand);
    }
    static UUID generateV4(Random random) noexcept;

    static UUID generateV7() noexcept {
        Random rand{};
        rand.seed(co::getCurrentTime());
        return generateV7(rand);
    }
    static UUID generateV7(Random random) noexcept;
};

Result CO_API write(UUID uuid, Writer writer) noexcept;


}
