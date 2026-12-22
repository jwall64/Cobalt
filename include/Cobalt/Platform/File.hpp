#pragma once

#include <Cobalt/Core/Types.hpp>
#include <Cobalt/Core/Enum.hpp>
#include <Cobalt/Core/String.hpp>
#include <Cobalt/Core/Result.hpp>
#include <Cobalt/Core/Stream.hpp>

#include <Cobalt/Platform/Allocator.hpp>
#include <Cobalt/Platform/PlatformDefines.hpp>

#if defined(CO_PLATFORM_WINDOWS)
#include <Cobalt/Platform/WindowsApi.hpp>
#define CO_PATH_SEPARATOR '\\'
#else
#define CO_PATH_SEPARATOR '/'
#endif

namespace co {


CO_BITWISE_ENUM(FileOpenFlag, FileOpenFlags) {
    READ = 1,
    WRITE = 2,
    CREATE = 4,
    APPEND = 8,
    CREATE_PARENTS = 16
};

enum class FileSeekOrigin : u8 {
    BEGIN,
    CURRENT,
    END
};


bool CO_API fileExists(StringView path) noexcept;
Result CO_API deleteFile(StringView path) noexcept;
Result CO_API createLink(StringView target, StringView path) noexcept;

bool CO_API isExecutable(StringView path) noexcept;
Result CO_API setExecutable(StringView path) noexcept;

u64 CO_API getModifyTime(StringView path) noexcept;
Result CO_API setModifyTime(StringView path, u64 modifyTime) noexcept;

Result CO_API makeDirectories(StringView path) noexcept;

StringView CO_API getWorkingDirectory() noexcept;
StringView CO_API getAppDataDirectory() noexcept;
StringView CO_API getTempDirectory() noexcept;

Result CO_API getOpenFileLimit(u64* currentLimit, u64* maxLimit) noexcept;
Result CO_API setOpenFileLimit(u64 limit) noexcept;


class CO_API FileChannel {
public:
    
    FileChannel() noexcept :
        _mHandle(0)
    { }

    FileChannel(const FileChannel& other) = delete;
    FileChannel(FileChannel&& other) noexcept :
        _mHandle(other._mHandle)
    {
        other._mHandle = 0;
    }

    ~FileChannel() noexcept {
        if(_mHandle == 0) return;
        _close();
        _mHandle = 0;
    }

    FileChannel& operator=(const FileChannel& other) = delete;
    FileChannel& operator=(FileChannel&& other) noexcept {
        if(&other == this) return *this;
        if(_mHandle != 0) _close();
        _mHandle = other._mHandle;
        other._mHandle = 0;
        return *this;
    }

    Writer writer() noexcept;
    Reader reader() noexcept;

    Result seek(isize offset, FileSeekOrigin origin, usize* outOffset) noexcept;
    Result offset(usize* offset) noexcept;

    static Result open(StringView path, FileChannel* outChannel, FileOpenFlag flag) noexcept {
        return open(path, outChannel, static_cast<FileOpenFlags>(flag));
    }

    static Result open(StringView path, FileChannel* outChannel, FileOpenFlags flags) noexcept;

private:

    void _close() noexcept;

#if defined(CO_PLATFORM_LINUX)
    int _mHandle;
#elif defined(CO_PLATFORM_WINDOWS)
    HANDLE _mHandle;
#endif
};

class CO_API FolderIterator {
public:
    FolderIterator() noexcept :
        _pHandle(nullptr)
    { }

    FolderIterator(const FolderIterator&) = delete;
    FolderIterator(FolderIterator&& other) noexcept :
        _pHandle(other._pHandle)
#if defined(CO_PLATFORM_WINDOWS) 
        ,
        _mAlloc(std::move(other._mAlloc)),
        _mLastName(other._mLastName)
#endif
    {
        other._pHandle = nullptr;
#if defined(CO_PLATFORM_WINDOWS)
        other._mLastName = {};
#endif
    }

    ~FolderIterator() noexcept { _close(); }

    FolderIterator& operator=(const FolderIterator&) = delete;
    FolderIterator& operator=(FolderIterator&& other) noexcept {
        if(&other == this) return *this;
        _close();
        _pHandle = other._pHandle;
        other._pHandle = nullptr;
#if defined(CO_PLATFORM_WINDOWS)
        _mAlloc = std::move(other._mAlloc);
        _mLastName = other._mLastName;
        other._mLastName = {};
#endif
        return *this;
    }

    bool next(StringView* name) noexcept;

    static Result create(StringView path, FolderIterator* outIterator) noexcept;

private:
    void _close() noexcept;

#if defined(CO_PLATFORM_LINUX)
    void* _pHandle;
#elif defined(CO_PLATFORM_WINDOWS)
    HANDLE _pHandle;
    Arena _mAlloc;
    StringView _mLastName;
#endif

};


} // namespace co
