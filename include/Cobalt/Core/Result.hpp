#pragma once

#include <Cobalt/Core/Types.hpp>


namespace co {

struct Result {
    i32 value;

    constexpr Result() : value(0) {}
    constexpr Result(i32 value) :
        value(value)
    { }

    constexpr operator i32() const {
        return value;
    }

    constexpr bool success() const {
        return value == 0;
    }

    constexpr bool error() const {
        return value < 0;
    }

    enum : i32 {
        SUCCESS = 0,

        END_OF_STREAM = 1,
        CANCELED = 2,
        NO_CHANGE = 3,

        INVALID_ARGUMENT = -1,
        INVALID_STATE = -2,
        OUT_OF_BOUNDS = -3,
        NOT_FOUND = -4,
        OUT_OF_MEMORY = -5,
        IO_ERROR = -6,
        UNEXPECTED_END_OF_STREAM = -7,
        UNEXPECTED_TOKEN = -8,
        THREAD_ERROR = -9,
        PROCESS_ERROR = -10,
        PERMISSION_ERROR = -11,
        OUT_OF_SPACE = -12,
        PARSE_ERROR = -13,
        TIMEOUT = -14,
        OS_ERROR = -15,
        FORMAT_ERROR = -16,
        INTERRUPTED = -17,
        LIBRARY_ERROR = -18,
        TOO_MANY_OPEN_FILES = -19,
        EXPIRED = -20,
        UNINITIALIZED = -21,

        UNIMPLEMENTED = -998,
        UNEXPECTED_ERROR = -999
    };

};



#ifndef NDEBUG 
void CO_API _reportCheckFailed(co::Result res, const char* file, i32 line);
#else
inline void _reportCheckFailed(co::Result, const char*, i32) {}
#endif


#define CO_CHECK(expr) { \
    co::Result _result = (expr); \
    if(_result.error()) { \
        co::_reportCheckFailed(_result.value, __FILE__, __LINE__); \
        return _result; \
    } \
}

}
