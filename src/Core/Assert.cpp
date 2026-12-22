#include <Cobalt/Core/Assert.hpp>

#include <Cobalt/Core/String.hpp>
#include <Cobalt/Platform/Logging.hpp>
#include <Cobalt/Platform/PlatformDefines.hpp>


#if defined(NDEBUG)

#include <stdlib.h>

void co::_assertionFailed(const char* message) noexcept {
    co::log(co::LogLevel::FATAL, "Assertion failed: ", message);
    exit(255);
}

#else 

void co::_assertionFailed(const char* message, const char* file, int line) noexcept {
    co::log(co::LogLevel::FATAL, "Assertion failed: ", message, " (", file, ":", line, ")");
    CO_DEBUG_BREAK();
}

#endif
