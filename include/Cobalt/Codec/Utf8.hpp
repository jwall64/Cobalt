#pragma once

#include <Cobalt/Core/Result.hpp>
#include <Cobalt/Core/Types.hpp>
#include <Cobalt/Core/Stream.hpp>

namespace co {

Result CO_API writeCodePoint(Writer writer, u32 codePoint);

Result CO_API readCodePoint(Reader reader, u32* outCodePoint);

} // namespace co
