#pragma once

//
// Operating Systems
//

#if defined(WIN32) || defined(_WIN32) || defined(__WIN32__)
#define CO_PLATFORM_WINDOWS
#ifndef _WIN64
#error "32-bit Windows Unsupported!"
#endif

#elif defined(__linux__)
#define CO_PLATFORM_LINUX
#if defined(__ANDROID__)
#define CO_PLATFORM_ANDROID
#endif

#elif defined(__APPLE__) && defined(__MACH__)
#define CO_PLATFORM_APPLE
#include <TargetConditionals.h>
#if TARGET_IPHONE_SIMULATOR
#define CO_PLATFORM_IOS
#define CO_PLATFORM_IOS_SIMULATOR
#elif TARGET_OS_IPHONE
#define CO_PLATFORM_IOS
#elif TARGET_OS_MAC
#define CO_PLATFORM_MACOS
#else
#error "Unknown Apple platform!"
#endif

#else
#error "Unknown platform!"

#endif


//
// Architectures
//
#if defined(__amd64__) or defined(__x86_64__) or defined(_M_X64)
#define CO_ARCH_AMD64

#elif defined(__i386__) or defined(_M_IX86)
#define CO_ARCH_X86

#elif defined(__aarch64__) or defined(_M_ARM64)
#define CO_ARCH_AARCH64
#endif


//
// Debug Breakpoints
//

#ifdef NDEBUG

#define CO_DEBUG_BREAK() exit(255)

#else // NDEBUG

// From https://github.com/nemequ/portable-snippets/blob/master/debug-trap/debug-trap.h
#if defined(__has_builtin) && !defined(__ibmxl__)

#if __has_builtin(__builtin_debugtrap)
#define CO_DEBUG_BREAK() __builtin_debugtrap()
#elif __has_builtin(__debugbreak) // __builtin_debugtrap
#define CO_DEBUG_BREAK() __debugbreak()
#endif // __debugbreak

#endif // __has_builtin

#if !defined(CO_DEBUG_BREAK)

#if defined(_MSC_VER) || defined(__INTEL_COMPILER)
#define CO_DEBUG_BREAK() __debugbreak()
#elif defined(__ARMCC_VERSION)
#define CO_DEBUG_BREAK() __breakpoint(42)
#elif defined(__ibmxl__) || defined(__xlC__)
#include <builtins.h>
#define CO_DEBUG_BREAK() __trap(42)
#elif defined(__DMC__) && defined(_M_IX86)
static inline void CO_DEBUG_BREAK(void) { __asm int 3h; }
#elif defined(__i386__) || defined(__x86_64__)
static inline void CO_DEBUG_BREAK(void) { __asm__ __volatile__("int3"); }
#elif defined(__thumb__)
static inline void CO_DEBUG_BREAK(void) { __asm__ __volatile__(".inst 0xde01"); }
#elif defined(__aarch64__)
static inline void CO_DEBUG_BREAK(void) { __asm__ __volatile__(".inst 0xd4200000"); }
#elif defined(__arm__)
static inline void CO_DEBUG_BREAK(void) { __asm__ __volatile__(".inst 0xe7f001f0"); }
#elif defined (__alpha__) && !defined(__osf__)
static inline void CO_DEBUG_BREAK(void) { __asm__ __volatile__("bpt"); }
#elif defined(_54_)
static inline void CO_DEBUG_BREAK(void) { __asm__ __volatile__("ESTOP"); }
#elif defined(_55_)
static inline void CO_DEBUG_BREAK(void) { __asm__ __volatile__(";\n .if (.MNEMONIC)\n ESTOP_1\n .else\n ESTOP_1()\n .endif\n NOP"); }
#elif defined(_64P_)
static inline void CO_DEBUG_BREAK(void) { __asm__ __volatile__("SWBP 0"); }
#elif defined(_6x_)
static inline void CO_DEBUG_BREAK(void) { __asm__ __volatile__("NOP\n .word 0x10000000"); }
#elif defined(__STDC_HOSTED__) && (__STDC_HOSTED__ == 0) && defined(__GNUC__)
#define CO_DEBUG_BREAK() __builtin_trap()
#else
#include <signal.h>
#if defined(SIGTRAP)
#define CO_DEBUG_BREAK() raise(SIGTRAP)
#else
#define CO_DEBUG_BREAK() raise(SIGABRT)
#endif
#endif

#endif // CO_DEBUG_BREAK

#endif // _NDEBUG
