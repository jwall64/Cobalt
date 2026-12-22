#include <Cobalt/Utility/UUID.hpp>

#include <Cobalt/Core/String.hpp>
#include <Cobalt/Platform/Time.hpp>
#include <Cobalt/Utility/Array.hpp>
#include <Cobalt/Utility/Random.hpp>

namespace {

constexpr u64 VERSION_MASK = 0xFFFFFFFFFFFF0FFFL;
constexpr u64 VARIANT_MASK = 0x3FFFFFFFFFFFFFFFL;

}

co::UUID co::UUID::generateV4(Random random) noexcept {
    u64 msb = random.next();
    u64 lsb = random.next();
    msb = 0x0000000000004000L | (msb & VERSION_MASK);
    lsb = 0x8000000000000000L | (lsb & VARIANT_MASK);
    return { .msb = msb, .lsb = lsb };
}

co::UUID co::UUID::generateV7(Random random) noexcept {
    u64 time = co::getCurrentTime();
    u64 msb = (time << 16) + (random.next() % 65535);
    u64 lsb = random.next();
    msb = 0x0000000000007000L | (msb & VERSION_MASK);
    lsb = 0x8000000000000000L | (lsb & VARIANT_MASK);
    return { .msb = msb, .lsb = lsb };
}


co::Result co::write(UUID uuid, Writer writer) noexcept {

    Array<u8, 36> hex{};

    co::writeHex(uuid.msb, BufferStream(hex.span()), 16, true);
    co::writeHex(uuid.lsb, BufferStream({ hex.data + 16 + 3, 16 }), 16, true);

    memmove(hex.data + 24, hex.data + 23, 12);
    memmove(hex.data + 14, hex.data + 12, 4);
    memmove(hex.data + 9,  hex.data + 8,  4);

    hex.data[8] = '-';
    hex.data[13] = '-';
    hex.data[18] = '-';
    hex.data[23] = '-';

    return writer.writeAll(hex.data, hex.size());
}

