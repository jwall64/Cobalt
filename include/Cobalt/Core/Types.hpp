#pragma once

#include <cstddef>
#include <cstdint>

namespace co {

typedef int8_t    i8;
typedef int16_t   i16;
typedef int32_t   i32;
typedef int64_t   i64;

typedef uint8_t   u8;
typedef uint16_t  u16;
typedef uint32_t  u32;
typedef uint64_t  u64;

typedef float     f32;
typedef double    f64;

typedef ptrdiff_t isize;
typedef size_t    usize;

}


#ifndef CO_GLOBAL_TYPES
#define CO_GLOBAL_TYPES 1
#endif 

#if CO_GLOBAL_TYPES

typedef int8_t    i8;
typedef int16_t   i16;
typedef int32_t   i32;
typedef int64_t   i64;

typedef uint8_t   u8;
typedef uint16_t  u16;
typedef uint32_t  u32;
typedef uint64_t  u64;

typedef float     f32;
typedef double    f64;

typedef ptrdiff_t isize;
typedef size_t    usize;

#endif
