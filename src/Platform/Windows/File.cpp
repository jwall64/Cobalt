#include <Cobalt/Platform/PlatformDefines.hpp>

#ifdef CO_PLATFORM_WINDOWS

#include <Cobalt/Core/Result.hpp>
#include <Cobalt/Core/Math.hpp>
#include <Cobalt/Core/Assert.hpp>
#include <Cobalt/Core/Stream.hpp>
#include <Cobalt/Platform/File.hpp>
#include <Cobalt/Platform/Allocator.hpp>
#include <Cobalt/Platform/Logging.hpp>
#include <Cobalt/Utility/StringBuilder.hpp>

#include "WindowsUtil.hpp"

#include <shlobj.h>
#include <aclapi.h>
#include <atomic>

namespace {

co::Result _toWidePath(co::StringView path, co::AllocationFrame* frame, wchar_t** outPath) noexcept {
    if(path.length() == 0) return co::Result::INVALID_ARGUMENT;

    usize sz = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path.data(), path.length(), nullptr, 0);
    if(sz == 0) return co::Result::INVALID_ARGUMENT;

    wchar_t* wpath = nullptr;
    co::Result rc = frame->allocate(&wpath, sz + 1);
    if(rc.error()) return rc;

    if(!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path.data(), path.length(), wpath, sz)) {
        return co::Result::INVALID_ARGUMENT;
    }
    wpath[sz] = L'\0';

    for(usize i = 0; i < sz; ++i) {
        if(wpath[i] == L'/') wpath[i] = L'\\';
    }

    *outPath = wpath;
    return co::Result::SUCCESS;
}

bool _hasExplicitExecuteAce(PACL dacl) noexcept {
    if(dacl == nullptr) return false;

    constexpr DWORD required = FILE_GENERIC_EXECUTE;
    for(WORD i = 0; i < dacl->AceCount; ++i) {
        ACE_HEADER* header = nullptr;
        if(!GetAce(dacl, i, reinterpret_cast<void**>(&header))) continue;
        if(header->AceType != ACCESS_ALLOWED_ACE_TYPE) continue;
        if(header->AceFlags & INHERITED_ACE) continue;

        ACCESS_ALLOWED_ACE* ace = reinterpret_cast<ACCESS_ALLOWED_ACE*>(header);
        if((ace->Mask & required) == required) {
            return true;
        }
    }
    return false;
}

} // namespace


bool co::fileExists(StringView path) noexcept {
    if(path.length() == 0) return false;

    AllocationFrame frame(Arena::threadLocal());
    wchar_t* wpath = nullptr;
    if(_toWidePath(path, &frame, &wpath).error()) return false;

    DWORD attributes = GetFileAttributesW(wpath);
    return attributes != INVALID_FILE_ATTRIBUTES;
}


co::Result co::deleteFile(StringView path) noexcept {
    if(path.length() == 0) return co::Result::INVALID_ARGUMENT;

    AllocationFrame frame(Arena::threadLocal());
    wchar_t* wpath = nullptr;
    CO_CHECK(_toWidePath(path, &frame, &wpath));

    if(!DeleteFileW(wpath)) {
        return Result::IO_ERROR;
    }

    return co::Result::SUCCESS;
}

co::Result co::createLink(StringView target, StringView path) noexcept {
    if(target.length() == 0 || path.length() == 0) return co::Result::INVALID_ARGUMENT;

    AllocationFrame frame(co::Arena::threadLocal());

    wchar_t* wtarget = nullptr;
    wchar_t* wpath = nullptr;
    CO_CHECK(_toWidePath(target, &frame, &wtarget));
    CO_CHECK(_toWidePath(path, &frame, &wpath));

    if(CreateHardLinkW(wpath, wtarget, 0)) {
        return co::Result::SUCCESS;
    }

    DWORD err = GetLastError();
    if(err != 0) {
        return co::Result::OS_ERROR;
    }
    return co::Result::SUCCESS;
}


bool co::isExecutable(StringView path) noexcept {
    if(path.length() == 0) return false;

    AllocationFrame frame(Arena::threadLocal());
    wchar_t* wpath = nullptr;
    if(_toWidePath(path, &frame, &wpath).error()) return false;

    PACL dacl = nullptr;
    PSECURITY_DESCRIPTOR sd = nullptr;
    DWORD rc = GetNamedSecurityInfoW(
        wpath,
        SE_FILE_OBJECT,
        DACL_SECURITY_INFORMATION,
        nullptr, nullptr, &dacl, nullptr,
        &sd
    );
    if(rc != ERROR_SUCCESS) {
        return false;
    }

    bool executable = _hasExplicitExecuteAce(dacl);
    if(sd) LocalFree(sd);
    return executable;
}

co::Result co::setExecutable(StringView path) noexcept {
    if(path.length() == 0) return co::Result::INVALID_ARGUMENT;

    AllocationFrame frame(Arena::threadLocal());
    wchar_t* wpath = nullptr;
    CO_CHECK(_toWidePath(path, &frame, &wpath));

    if(isExecutable(path)) {
        return co::Result::SUCCESS;
    }

    PACL oldDacl = nullptr;
    PACL newDacl = nullptr;
    PSECURITY_DESCRIPTOR sd = nullptr;

    DWORD rc = GetNamedSecurityInfoW(
        wpath,
        SE_FILE_OBJECT,
        DACL_SECURITY_INFORMATION,
        nullptr, nullptr, &oldDacl, nullptr,
        &sd
    );
    if(rc != ERROR_SUCCESS) {
        return co::Result::OS_ERROR;
    }

    BYTE sidBuffer[SECURITY_MAX_SID_SIZE];
    PSID usersSid = reinterpret_cast<PSID>(sidBuffer);
    DWORD sidSize = sizeof(sidBuffer);
    if(!CreateWellKnownSid(WinBuiltinUsersSid, nullptr, usersSid, &sidSize)) {
        if(sd) LocalFree(sd);
        return co::Result::OS_ERROR;
    }

    EXPLICIT_ACCESS_W ea{};
    ea.grfAccessPermissions = FILE_GENERIC_EXECUTE;
    ea.grfAccessMode = GRANT_ACCESS;
    ea.grfInheritance = NO_INHERITANCE;
    ea.Trustee.TrusteeForm = TRUSTEE_IS_SID;
    ea.Trustee.TrusteeType = TRUSTEE_IS_GROUP;
    ea.Trustee.ptstrName = reinterpret_cast<LPWSTR>(usersSid);

    rc = SetEntriesInAclW(1, &ea, oldDacl, &newDacl);
    if(rc != ERROR_SUCCESS) {
        if(sd) LocalFree(sd);
        return co::Result::OS_ERROR;
    }

    rc = SetNamedSecurityInfoW(
        wpath,
        SE_FILE_OBJECT,
        DACL_SECURITY_INFORMATION,
        nullptr, nullptr, newDacl, nullptr
    );
    LocalFree(newDacl);
    if(sd) LocalFree(sd);

    if(rc != ERROR_SUCCESS) {
        return co::Result::OS_ERROR;
    }
    return co::Result::SUCCESS;
}


u64 co::getModifyTime(StringView path) noexcept {
    if(path.length() == 0) return 0;

    co::AllocationFrame frame(co::Arena::threadLocal());
    wchar_t* fileName = nullptr;
    if(_toWidePath(path, &frame, &fileName).error()) return 0;

    WIN32_FILE_ATTRIBUTE_DATA attr;
    if(!GetFileAttributesExW(fileName, GetFileExInfoStandard, &attr)) {
        return 0;
    }

    ULARGE_INTEGER li;
    li.HighPart = attr.ftLastWriteTime.dwHighDateTime;
    li.LowPart = attr.ftLastWriteTime.dwLowDateTime;

    constexpr static u64 _diff = 116444736000000000ULL;
    return (li.QuadPart - _diff) / 10000ULL;
}

co::Result co::setModifyTime(StringView path, u64 modifyTime) noexcept {
    if(path.length() == 0) return co::Result::INVALID_ARGUMENT;

    co::AllocationFrame frame(co::Arena::threadLocal());
    wchar_t* fileName = nullptr;
    CO_CHECK(_toWidePath(path, &frame, &fileName));

    HANDLE h = CreateFileW(
        fileName,
        FILE_WRITE_ATTRIBUTES,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    );

    if(h == INVALID_HANDLE_VALUE) {
        return Result::OS_ERROR;
    }

    constexpr static u64 _diff = 116444736000000000ULL;

    ULARGE_INTEGER li{};
    li.QuadPart = (modifyTime * 10000ULL) + _diff;

    FILETIME ft{};
    ft.dwHighDateTime = li.HighPart;
    ft.dwLowDateTime = li.LowPart;

    if(!SetFileTime(h, nullptr, nullptr, &ft)) {
        CloseHandle(h);
        return Result::IO_ERROR;
    }

    CloseHandle(h);
    return co::Result::SUCCESS;
}


co::Result co::makeDirectories(StringView path) noexcept {
    if(path.length() == 0) return co::Result::INVALID_ARGUMENT;

    AllocationFrame frame(Arena::threadLocal());
    wchar_t* wpath = nullptr;
    CO_CHECK(_toWidePath(path, &frame, &wpath));

    usize length = wcslen(wpath);
    usize index = 0;

    if(length >= 2 && wpath[1] == L':') {
        index = 2; // Skip drive specifier, e.g. "C:"
    }
    if(length >= 2 && wpath[0] == L'\\' && wpath[1] == L'\\') {
        index = 2; // UNC path: skip the server and share names
        for(int part = 0; part < 2; ++part) {
            while(index < length && wpath[index] == L'\\') ++index;
            while(index < length && wpath[index] != L'\\') ++index;
        }
    }

    while(index < length) {
        while(index < length && wpath[index] == L'\\') ++index;
        if(index >= length) break;

        usize end = index;
        while(end < length && wpath[end] != L'\\') ++end;

        wchar_t saved = wpath[end];
        wpath[end] = L'\0';
        if(!CreateDirectoryW(wpath, nullptr)) {
            if(GetLastError() != ERROR_ALREADY_EXISTS) {
                return co::Result::IO_ERROR;
            }
        }
        wpath[end] = saved;
        index = end;
    }

    return co::Result::SUCCESS;
}


co::StringView co::getWorkingDirectory() noexcept {

    static char* _data;
    static usize _length;

    if(_length == 0) {

        DWORD wsize = GetCurrentDirectoryW(0, nullptr);
        if(wsize == 0) return {};

        wchar_t* temp;
        AllocationFrame frame = Arena::threadLocal();
        frame.allocate(&temp, wsize);

        wsize = GetCurrentDirectoryW(wsize, temp);
        if(wsize == 0) return {};

        int utfSize = WideCharToMultiByte(CP_UTF8, 0, temp, wsize, nullptr, 0, nullptr, nullptr);
        if(utfSize <= 0) return {};

        _data = new char[utfSize + 1];
        if(_data == nullptr) return {};

        _length = static_cast<usize>(utfSize);
        WideCharToMultiByte(CP_UTF8, 0, temp, wsize, _data, utfSize, nullptr, nullptr);
        _data[_length] = '\0';
    }
    return StringView(_data, _length, true);
}

co::StringView co::getAppDataDirectory() noexcept {

    static char* _data;
    static usize _length;

    if(_length == 0) {

        PWSTR path = nullptr;
        HRESULT hr = SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &path);
        if(FAILED(hr) || path == nullptr) return {};

        DWORD len = static_cast<DWORD>(wcslen(path));
        int utfSize = WideCharToMultiByte(CP_UTF8, 0, path, len, nullptr, 0, nullptr, nullptr);
        if(utfSize <= 0) {
            CoTaskMemFree(path);
            return {};
        }

        _data = new char[utfSize + 1];
        if(_data == nullptr) {
            CoTaskMemFree(path);
            return {};
        }

        _length = static_cast<usize>(utfSize);
        WideCharToMultiByte(CP_UTF8, 0, path, len, _data, utfSize, nullptr, nullptr);
        _data[_length] = '\0';
        CoTaskMemFree(path);
    }
    return StringView(_data, _length, true);
}


co::StringView co::getTempDirectory() noexcept {

    static char* _data;
    static usize _length;

    if(_length == 0) {

        DWORD wsize = GetTempPathW(0, nullptr);
        if(wsize == 0) return {};

        wchar_t* temp;
        AllocationFrame frame = Arena::threadLocal();
        frame.allocate(&temp, wsize);

        wsize = GetTempPathW(wsize, temp);
        if(wsize == 0) return {};

        int utfSize = WideCharToMultiByte(CP_UTF8, 0, temp, wsize, nullptr, 0, nullptr, nullptr);
        if(utfSize <= 0) return {};

        _data = new char[utfSize + 1];
        if(_data == nullptr) return {};

        _length = static_cast<usize>(utfSize);
        WideCharToMultiByte(CP_UTF8, 0, temp, wsize, _data, utfSize, nullptr, nullptr);
        _data[_length] = '\0';
    }
    return StringView(_data, _length, true);
}

co::Result co::getOpenFileLimit(u64* currentLimit, u64* maxLimit) noexcept {
    if(currentLimit) *currentLimit = 16711680;
    if(maxLimit) *maxLimit = 16711680;
    return co::Result::SUCCESS;
}

co::Result co::setOpenFileLimit(u64 limit) noexcept {
    return co::Result::NO_CHANGE;
}


co::Writer co::FileChannel::writer() noexcept {
    if(_mHandle == 0 || _mHandle == INVALID_HANDLE_VALUE) return NullStream();
    return {
        .impl = _mHandle,
        .pfnWrite = co::win::writeHandle
    };
}

co::Reader co::FileChannel::reader() noexcept {
    if(_mHandle == 0 || _mHandle == INVALID_HANDLE_VALUE) return NullStream();
    return {
        .impl = _mHandle,
        .pfnRead = co::win::readHandle
    };
}

co::Result co::FileChannel::seek(isize offset, FileSeekOrigin origin, usize* outOffset) noexcept {
    if(_mHandle == 0 || _mHandle == INVALID_HANDLE_VALUE) {
        return co::Result::UNINITIALIZED;
    }

    DWORD method = FILE_BEGIN;
    switch(origin) {
        case FileSeekOrigin::BEGIN:
            method = FILE_BEGIN;
            break;
        case FileSeekOrigin::CURRENT:
            method = FILE_CURRENT;
            break;
        case FileSeekOrigin::END:
            method = FILE_END;
            break;
    }

    LARGE_INTEGER distance;
    distance.QuadPart = offset;

    LARGE_INTEGER newPtr;

    if(!SetFilePointerEx(_mHandle, distance, &newPtr, method)) {
        return co::Result::IO_ERROR;
    }
    if(outOffset) {
        *outOffset = static_cast<usize>(newPtr.QuadPart);
    }

    return co::Result::SUCCESS;
}

co::Result co::FileChannel::offset(usize* outOffset) noexcept {
    if(_mHandle == 0 || _mHandle == INVALID_HANDLE_VALUE) {
        return co::Result::UNINITIALIZED;
    }

    LARGE_INTEGER dist{};
    dist.QuadPart = 0;

    LARGE_INTEGER newPtr{};
    if(!SetFilePointerEx(_mHandle, dist, &newPtr, FILE_CURRENT)) {
        return co::Result::IO_ERROR;
    }
    if(outOffset) {
        *outOffset = static_cast<usize>(newPtr.QuadPart);
    }
    return co::Result::SUCCESS;
}



co::Result co::FileChannel::open(StringView path, FileChannel* outChannel, FileOpenFlags flags) noexcept {
    if(path.length() == 0 || outChannel == nullptr) {
        return co::Result::INVALID_ARGUMENT;
    }

    DWORD desiredAccess = 0;
    DWORD creationDisposition = 0;

    if(flags & FileOpenFlag::READ) {
        desiredAccess |= GENERIC_READ;
    }
    if(flags & FileOpenFlag::WRITE) {
        desiredAccess |= GENERIC_WRITE;
    }

    if(desiredAccess == 0) {
        return co::Result::INVALID_ARGUMENT;
    }

    if(flags & FileOpenFlag::CREATE) {
        desiredAccess |= GENERIC_WRITE;
        creationDisposition = (flags & FileOpenFlag::APPEND) ? OPEN_ALWAYS : CREATE_ALWAYS;

        if(flags & FileOpenFlag::CREATE_PARENTS) {
            usize last = 0;
            for(usize i = path.length(); i > 0; --i) {
                if(path[i - 1] == '\\' || path[i - 1] == '/') {
                    last = i - 1;
                    break;
                }
            }
            if(last > 0) {
                (void)makeDirectories(path.slice(0, last));
            }
        }
    }
    else {
        creationDisposition = OPEN_EXISTING;
        if((flags & FileOpenFlag::WRITE) && !(flags & FileOpenFlag::APPEND)) {
            creationDisposition = TRUNCATE_EXISTING;
        }
    }

    co::AllocationFrame frame(co::Arena::threadLocal());
    wchar_t* fileName = nullptr;
    CO_CHECK(_toWidePath(path, &frame, &fileName));

    HANDLE handle = CreateFileW(
        fileName,
        desiredAccess,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr,
        creationDisposition,
        0,
        nullptr
    );

    if(handle == INVALID_HANDLE_VALUE) {
        DWORD err = GetLastError();
        CO_DEBUG("Failed to open file: ", path, " (", err, ")");
        switch(err) {
            case ERROR_FILE_NOT_FOUND:
            case ERROR_PATH_NOT_FOUND: return co::Result::NOT_FOUND;
            case ERROR_TOO_MANY_OPEN_FILES: return co::Result::TOO_MANY_OPEN_FILES;
            default: return co::Result::IO_ERROR;
        }
    }

    if(flags & FileOpenFlag::APPEND) {
        LARGE_INTEGER zero{};
        zero.QuadPart = 0;
        if(!SetFilePointerEx(handle, zero, nullptr, FILE_END)) {
            CloseHandle(handle);
            return co::Result::IO_ERROR;
        }
    }

    outChannel->_close();
    outChannel->_mHandle = handle;
    return co::Result::SUCCESS;
}


void co::FileChannel::_close() noexcept {
    if(_mHandle != 0 && _mHandle != INVALID_HANDLE_VALUE) {
        CloseHandle(_mHandle);
    }
    _mHandle = nullptr;
}


bool co::FolderIterator::next(StringView* name) noexcept {
    if(_pHandle == nullptr || name == nullptr) return false;

    if(_mLastName.length() != 0) {
        *name = _mLastName;
        _mLastName = {};
        return true;
    }

    _mAlloc.asAllocator().popTo(0);

    WIN32_FIND_DATAW data{};
    if(!FindNextFileW(_pHandle, &data)) {
        *name = StringView{};
        return false;
    }

    DWORD fileNameLen = static_cast<DWORD>(wcslen(data.cFileName));

    int utfSize = WideCharToMultiByte(CP_UTF8, 0, data.cFileName, fileNameLen, nullptr, 0, nullptr, nullptr);
    if(utfSize <= 0) return false;

    char* fileName = nullptr;
    CO_CHECK(_mAlloc.asAllocator().allocate(&fileName, utfSize));

    WideCharToMultiByte(CP_UTF8, 0, data.cFileName, fileNameLen, fileName, utfSize, nullptr, nullptr);

    _mLastName = StringView(fileName, static_cast<usize>(utfSize));
    *name = _mLastName;
    return true;
}

co::Result co::FolderIterator::create(StringView path, FolderIterator* outIterator) noexcept {
    if(path.length() == 0 || outIterator == nullptr) {
        return co::Result::INVALID_ARGUMENT;
    }

    outIterator->_close();
    outIterator->_mAlloc = Arena();

    CO_CHECK(Arena::create(MAXSHORT * 2, &outIterator->_mAlloc));
    WIN32_FIND_DATAW data{};

    {
        AllocationFrame frame(outIterator->_mAlloc);

        usize sz = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path.data(), path.length(), nullptr, 0);
        if(sz == 0) return Result::INVALID_ARGUMENT;

        wchar_t* folderPath = nullptr;
        frame.allocate(&folderPath, sz + 3);
        if(!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path.data(), path.length(), folderPath, sz)) {
            return Result::INVALID_ARGUMENT;
        }
        for(usize i = 0; i < sz; ++i) {
            if(folderPath[i] == L'/') folderPath[i] = L'\\';
        }
        folderPath[sz] = L'\\';
        folderPath[sz + 1] = L'*';
        folderPath[sz + 2] = L'\0';

        HANDLE handle = FindFirstFileW(folderPath, &data);
        if(handle == INVALID_HANDLE_VALUE) {
            return co::Result::IO_ERROR;
        }

        outIterator->_pHandle = handle;
    }

    DWORD fileNameLen = static_cast<DWORD>(wcslen(data.cFileName));

    int utfSize = WideCharToMultiByte(CP_UTF8, 0, data.cFileName, fileNameLen, nullptr, 0, nullptr, nullptr);
    if(utfSize <= 0) return co::Result::IO_ERROR;

    char* fileName = nullptr;
    CO_CHECK(outIterator->_mAlloc.asAllocator().allocate(&fileName, utfSize));

    WideCharToMultiByte(CP_UTF8, 0, data.cFileName, fileNameLen, fileName, utfSize, nullptr, nullptr);

    outIterator->_mLastName = StringView(fileName, static_cast<usize>(utfSize));

    return co::Result::SUCCESS;
}


void co::FolderIterator::_close() noexcept {
    if(_pHandle != nullptr) {
        FindClose(_pHandle);
        _pHandle = nullptr;
    }
    _mLastName = {};
}


#endif
