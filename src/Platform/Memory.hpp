#pragma once

#include <Cobalt/Core/Types.hpp>
#include <Cobalt/Core/Result.hpp>

namespace co {

usize pageSize();

Result mapMemory(usize amount, void** outMemory);
Result unmapMemory(void* ptr, usize amount);

Result commitMemory(void* ptr, usize amount);
Result decommitMemory(void* ptr, usize amount);

}
