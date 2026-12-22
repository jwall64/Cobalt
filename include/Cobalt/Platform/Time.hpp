#pragma once

#include <Cobalt/Core/Types.hpp>
#include <Cobalt/Core/Result.hpp>

namespace co {

u64 CO_API getCurrentTime() noexcept;

Result CO_API utcFromComponents(u32 year, u8 month, u8 day, u8 hour, u8 minute, u8 second, u64* out) noexcept;

}
