#include <Cobalt/Platform/PlatformDefines.hpp>
#ifdef CO_PLATFORM_LINUX

#include <Cobalt/Platform/DynamicLibrary.hpp>

#include <Cobalt/Core/Result.hpp>
#include <Cobalt/Platform/Logging.hpp>
#include <Cobalt/Platform/Allocator.hpp>
#include <Cobalt/Utility/StringBuilder.hpp>

#include <dlfcn.h>

co::DynamicLibrary::~DynamicLibrary() noexcept {
    if(_pHandle) {
        ::dlclose(_pHandle);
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

    dlerror(); // Clear dlerror
    void* sym = dlsym(_pHandle, name.data());

    const char* err = dlerror();
    if(err) {
        co::log(co::LogLevel::ERROR, "Failed to find symbol: ", name, " (", err, ")");
        return co::Result::IO_ERROR;
    }

    *outSym = sym;
    return co::Result::SUCCESS;
}

co::Result co::DynamicLibrary::load(StringView path, DynamicLibrary* outLibrary) noexcept {

    if(path.length() == 0 || outLibrary == nullptr) {
        return co::Result::INVALID_ARGUMENT;
    }

    co::AllocationFrame frame(co::Arena::threadLocal());
    if(!path.nullTerminated()) {
        CO_CHECK(co::StringBuilder::nullTerminate(path, &path, &frame));
    }

    void* handle = ::dlopen(path.data(), RTLD_LAZY);
    if(handle == nullptr) {
        const char* err = dlerror();
        co::log(co::LogLevel::ERROR, "Failed to load library: ", path, " (", err, ")");
        return co::Result::IO_ERROR;
    }

    if(outLibrary->_pHandle != nullptr) {
        ::dlclose(outLibrary->_pHandle);
    }
    outLibrary->_pHandle = handle;
    return co::Result::SUCCESS;
}

#endif // CO_PLATFORM_LINUX
