#include <Cobalt/Platform/PlatformDefines.hpp>
#ifdef CO_PLATFORM_WINDOWS


#include <Cobalt/Platform/DynamicLibrary.hpp>

#include <Cobalt/Core/Result.hpp>
#include <Cobalt/Platform/Logging.hpp>
#include <Cobalt/Platform/Allocator.hpp>
#include <Cobalt/Utility/StringBuilder.hpp>

#include "WindowsUtil.hpp"


co::DynamicLibrary::~DynamicLibrary() noexcept {
    if(_pHandle) {
        FreeLibrary(*reinterpret_cast<HMODULE*>(&_pHandle));
        _pHandle = nullptr;
    }
}

co::Result co::DynamicLibrary::_findSymbol(StringView name, void** outSym) noexcept {

    if(_pHandle == nullptr) {
        return co::Result::UNINITIALIZED;
    }
    if(outSym == nullptr || name.length() == 0) {
        return co::Result::INVALID_ARGUMENT;
    }

    co::AllocationFrame frame(co::Arena::threadLocal());
    if(!name.nullTerminated()) {
        CO_CHECK(co::StringBuilder::nullTerminate(name, &name, &frame));
    }
    FARPROC sym = GetProcAddress(*reinterpret_cast<HMODULE*>(&_pHandle), name.data());

    if(sym == nullptr) {
        co::log(co::LogLevel::ERROR, "Failed to find symbol: ", name);
        return co::Result::IO_ERROR;
    }

    *outSym = reinterpret_cast<void*>(sym);
    return co::Result::SUCCESS;
}

co::Result co::DynamicLibrary::load(StringView path, DynamicLibrary* outLibrary) noexcept {

    if(path.length() == 0 || outLibrary == nullptr) {
        return co::Result::INVALID_ARGUMENT;
    }

    co::AllocationFrame frame(co::Arena::threadLocal());

    usize sz = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path.data(), path.length(), nullptr, 0);
    if(sz == 0) return Result::INVALID_ARGUMENT;

    wchar_t* fileName;

    frame.allocate(&fileName, sz + 1);
    if(!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path.data(), path.length(), fileName, sz)) {
        return Result::INVALID_ARGUMENT;
    }

    HMODULE handle = LoadLibraryW(fileName);
    if(handle == nullptr) {
        co::log(co::LogLevel::ERROR, "Failed to load library: ", path);
        return co::Result::IO_ERROR;
    }

    if(outLibrary->_pHandle != nullptr) {
        FreeLibrary(*reinterpret_cast<HMODULE*>(&outLibrary->_pHandle));
    }
    outLibrary->_pHandle = handle;
    return co::Result::SUCCESS;
}


#endif // CO_PLATFORM_WINDOWS
