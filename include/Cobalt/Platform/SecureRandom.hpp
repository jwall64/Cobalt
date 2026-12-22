#pragma once

#include <Cobalt/Core/Types.hpp>
#include <Cobalt/Core/Span.hpp>
#include <Cobalt/Core/Result.hpp>

namespace co {

Result CO_API secureRandom(Span<u8> buffer) noexcept;

}
