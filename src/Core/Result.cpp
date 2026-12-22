#include <Cobalt/Core/Result.hpp>
#include <Cobalt/Platform/Logging.hpp>

#ifndef NDEBUG 

void co::_reportCheckFailed(co::Result res, const char* file, i32 line) {
    co::log(co::LogLevel::WARN, "Check failed! (", res, ") @", file, ":", line); 
}

#endif
