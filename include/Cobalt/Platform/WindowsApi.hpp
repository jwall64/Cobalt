#pragma once

#include <Cobalt/Platform/PlatformDefines.hpp>
#ifdef CO_PLATFORM_WINDOWS

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif 

#ifndef NOMINMAX
#define NOMINMAX
#endif

#ifndef NOGDI
#define NOGDI
#endif

#include <windows.h>

#endif
