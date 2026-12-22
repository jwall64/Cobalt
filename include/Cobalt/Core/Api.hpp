#pragma once


#ifdef CO_BUILD_SHARED

#ifdef CO_EXPORT

#ifdef _MSC_VER
#define CO_API __declspec(dllexport)
#else
#define CO_API __attribute__((visibility("default")))
#endif

#else 

#ifdef _MSC_VER
#define CO_API __declspec(dllimport)
#else
#define CO_API
#endif

#endif

#else

#define CO_API

#endif
