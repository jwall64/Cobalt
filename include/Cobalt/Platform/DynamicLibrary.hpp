#pragma once

#include <Cobalt/Core/Result.hpp>
#include <Cobalt/Core/String.hpp>
#include <Cobalt/Platform/PlatformDefines.hpp>

#include <utility>

#if defined(CO_PLATFORM_LINUX)
#define CO_DYNAMIC_LIBRARY_FILE_EXT ".so"
#elif defined(CO_PLATFORM_WINDOWS)
#define CO_DYNAMIC_LIBRARY_FILE_EXT ".dll"
#elif defined(CO_PLATFORM_MACOS)
#define CO_DYNAMIC_LIBRARY_FILE_EXT ".dylib"
#endif


namespace co {


class CO_API DynamicLibrary {
public:

    DynamicLibrary() noexcept = default;

    DynamicLibrary(const DynamicLibrary& other) = delete;
    inline DynamicLibrary(DynamicLibrary&& other) noexcept :
        _pHandle(other._pHandle) 
    {
        other._pHandle = nullptr;
    }

    ~DynamicLibrary() noexcept;

    DynamicLibrary& operator=(const DynamicLibrary& other) = delete;
    DynamicLibrary& operator=(DynamicLibrary&& other) noexcept {
        if(&other == this) return *this;
        DynamicLibrary temp(std::move(*this));
        _pHandle = other._pHandle;
        other._pHandle = nullptr;
        return *this;
    }

    template<typename T>
    Result findSymbol(StringView name, T* outSym) noexcept {
        return _findSymbol(name, reinterpret_cast<void**>(outSym));
    }

    static Result load(StringView path, DynamicLibrary* outLibrary) noexcept;

private:

    Result _findSymbol(StringView name, void** outSym) noexcept;
    void* _pHandle = nullptr;

};


} // namespace co 
