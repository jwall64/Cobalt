#include <Cobalt/Platform/PlatformDefines.hpp>

#ifdef CO_PLATFORM_WINDOWS

#include "WindowsUtil.hpp"

#include <Cobalt/Platform/Time.hpp>

namespace {

constexpr static u64 _timeDiff = 116444736000000000ULL;

}

u64 co::getCurrentTime() noexcept {

    FILETIME ft{};
    GetSystemTimeAsFileTime(&ft);

    ULARGE_INTEGER uli{};
    uli.LowPart = ft.dwLowDateTime;
    uli.HighPart = ft.dwHighDateTime;

    return (uli.QuadPart - _timeDiff) / 10000ULL;
}

co::Result co::utcFromComponents(u32 year, u8 month, u8 day, u8 hour,
                                   u8 minute, u8 second, u64* out) noexcept {
    if (out == nullptr || year > 9999 || year < 1970 || month > 12 ||
        month < 1 || day > 31 || day < 1 || hour > 23 || minute > 59 || second > 59)
        return co::Result::INVALID_ARGUMENT;


    SYSTEMTIME st{};
    st.wYear = static_cast<WORD>(year);
    st.wMonth = static_cast<WORD>(month);
    st.wDay = static_cast<WORD>(day);
    st.wHour = static_cast<WORD>(hour);
    st.wMinute = static_cast<WORD>(minute);
    st.wSecond = static_cast<WORD>(second);

    FILETIME ft{};
    if(!SystemTimeToFileTime(&st, &ft)) {
        return co::Result::OS_ERROR;
    }

    ULARGE_INTEGER uli{};
    uli.LowPart = ft.dwLowDateTime;
    uli.HighPart = ft.dwHighDateTime;

    *out = (uli.QuadPart - _timeDiff) / 10000ULL;
    return co::Result::SUCCESS;
}

#endif
