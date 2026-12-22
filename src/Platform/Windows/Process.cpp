#include "Cobalt/Core/Result.hpp"
#include <Cobalt/Platform/PlatformDefines.hpp>

#if defined(CO_PLATFORM_WINDOWS)

#include <Cobalt/Core/Result.hpp>
#include <Cobalt/Core/String.hpp>
#include <Cobalt/Core/Assert.hpp>
#include <Cobalt/Platform/Allocator.hpp>
#include <Cobalt/Platform/Process.hpp>
#include <Cobalt/Utility/Array.hpp>
#include <Cobalt/Utility/StringBuilder.hpp>
#include <Cobalt/Utility/Sort.hpp>
#include <Cobalt/Platform/Logging.hpp>

#include "WindowsUtil.hpp"



namespace {

co::Result _utf8ToWide(co::StringView str, co::AllocationFrame* frame, wchar_t** out, usize* outLength = nullptr) noexcept {
    if(str.length() == 0) return co::Result::INVALID_ARGUMENT;

    usize sz = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, str.data(), str.length(), nullptr, 0);
    if(sz == 0) return co::Result::INVALID_ARGUMENT;

    wchar_t* wide = nullptr;
    CO_CHECK(frame->allocate(&wide, sz + 1));
    if(!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, str.data(), str.length(), wide, sz)) {
        return co::Result::INVALID_ARGUMENT;
    }
    wide[sz] = L'\0';
    *out = wide;
    if(outLength) *outLength = sz;
    return co::Result::SUCCESS;
}

co::Result _buildEnvironmentBlock(co::Span<co::EnvVar> overrides, co::AllocationFrame* frame, wchar_t** outBlock) noexcept {
    usize overrideCount = overrides.length();
    if(overrideCount == 0) return co::Result::INVALID_ARGUMENT;

    wchar_t** overrideEntries = nullptr;
    CO_CHECK(frame->allocate(&overrideEntries, overrideCount));

    for(usize i = 0; i < overrideCount; ++i) {
        usize keyChars = 0;
        usize valueChars = 0;
        wchar_t* key = nullptr;
        wchar_t* value = nullptr;
        CO_CHECK(_utf8ToWide(overrides[i].variable, frame, &key, &keyChars));
        if(overrides[i].value.length() == 0) {
            value = key + keyChars; // empty value
        }
        else {
            CO_CHECK(_utf8ToWide(overrides[i].value, frame, &value, &valueChars));
        }

        wchar_t* entry = nullptr;
        CO_CHECK(frame->allocate(&entry, keyChars + 1 + valueChars + 1));
        memcpy(entry, key, keyChars * sizeof(wchar_t));
        entry[keyChars] = L'=';
        if(valueChars > 0) {
            memcpy(entry + keyChars + 1, value, valueChars * sizeof(wchar_t));
        }
        entry[keyChars + 1 + valueChars] = L'\0';
        overrideEntries[i] = entry;
    }

    LPWCH parentEnv = GetEnvironmentStringsW();
    usize parentCount = 0;
    if(parentEnv != nullptr) {
        const wchar_t* p = parentEnv;
        while(*p != L'\0') {
            p += wcslen(p) + 1;
            ++parentCount;
        }
    }

    wchar_t** entries = nullptr;
    CO_CHECK(frame->allocate(&entries, parentCount + overrideCount));
    usize entryCount = 0;

    if(parentEnv != nullptr) {
        const wchar_t* p = parentEnv;
        while(*p != L'\0') {
            const wchar_t* eq = wcschr(p, L'=');
            int keyChars = eq ? static_cast<int>(eq - p) : static_cast<int>(wcslen(p));

            bool shadowed = false;
            for(usize i = 0; i < overrideCount; ++i) {
                const wchar_t* oeq = wcschr(overrideEntries[i], L'=');
                int okeyChars = oeq ? static_cast<int>(oeq - overrideEntries[i]) : static_cast<int>(wcslen(overrideEntries[i]));
                if(keyChars == okeyChars &&
                   CompareStringOrdinal(p, keyChars, overrideEntries[i], okeyChars, TRUE) == CSTR_EQUAL) {
                    shadowed = true;
                    break;
                }
            }

            if(!shadowed) {
                usize len = wcslen(p);
                wchar_t* copy = nullptr;
                CO_CHECK(frame->allocate(&copy, len + 1));
                memcpy(copy, p, (len + 1) * sizeof(wchar_t));
                entries[entryCount++] = copy;
            }
            p += wcslen(p) + 1;
        }
        FreeEnvironmentStringsW(parentEnv);
    }

    for(usize i = 0; i < overrideCount; ++i) {
        entries[entryCount++] = overrideEntries[i];
    }

    // Windows requires the environment block to be sorted case-insensitively,
    // with '='-prefixed hidden entries first.
    auto cmpEntry = [](const void* a, const void* b) -> int {
        const wchar_t* sa = *static_cast<const wchar_t* const*>(a);
        const wchar_t* sb = *static_cast<const wchar_t* const*>(b);
        bool ha = sa[0] == L'=';
        bool hb = sb[0] == L'=';
        if(ha != hb) return ha ? -1 : 1;
        return static_cast<int>(CompareStringOrdinal(sa, -1, sb, -1, TRUE)) - CSTR_EQUAL;
    };
    qsort(entries, entryCount, sizeof(wchar_t*), cmpEntry);

    usize total = 1;
    for(usize i = 0; i < entryCount; ++i) {
        total += wcslen(entries[i]) + 1;
    }

    wchar_t* block = nullptr;
    CO_CHECK(frame->allocate(&block, total));
    usize pos = 0;
    for(usize i = 0; i < entryCount; ++i) {
        usize len = wcslen(entries[i]);
        memcpy(block + pos, entries[i], (len + 1) * sizeof(wchar_t));
        pos += len + 1;
    }
    block[pos] = L'\0';
    *outBlock = block;
    return co::Result::SUCCESS;
}

co::Result _launchSubprocess(co::StringView commandLine, const co::ProcessCreateOptions& options, HANDLE* outHandle, HANDLE* outStdoutHandle, HANDLE* outJobHandle) noexcept {

    *outHandle = nullptr;
    *outStdoutHandle = nullptr;
    *outJobHandle = nullptr;

    if(options.outputMode == co::ProcessOutputMode::REDIRECT && options.outputRedirectFile.empty()) {
        return co::Result::INVALID_ARGUMENT;
    }

    co::AllocationFrame frame(co::Arena::threadLocal());

    wchar_t* wdata = nullptr;
    CO_CHECK(_utf8ToWide(commandLine, &frame, &wdata));

    wchar_t* env = nullptr;
    if(options.environment.length() > 0) {
        CO_CHECK(_buildEnvironmentBlock(options.environment, &frame, &env));
    }

    wchar_t* workingDir = nullptr;
    if(!options.workingDir.empty()) {
        CO_CHECK(_utf8ToWide(options.workingDir, &frame, &workingDir));
        for(usize i = 0; workingDir[i] != L'\0'; ++i) {
            if(workingDir[i] == L'/') workingDir[i] = L'\\';
        }
    }

    if(options.killOnClose) {
        *outJobHandle = CreateJobObjectW(nullptr, nullptr);
        if(*outJobHandle == nullptr) {
            CO_ERROR("Failed to create job object!");
            return co::Result::OS_ERROR;
        }

        JOBOBJECT_EXTENDED_LIMIT_INFORMATION info = {};
        info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;

        if(!SetInformationJobObject(*outJobHandle, JobObjectExtendedLimitInformation, &info, sizeof(info))) {
            CloseHandle(*outJobHandle);
            *outJobHandle = nullptr;
            return co::Result::PROCESS_ERROR;
        }
    }

    SECURITY_ATTRIBUTES security = {
        .nLength = sizeof(SECURITY_ATTRIBUTES),
        .lpSecurityDescriptor = nullptr,
        .bInheritHandle = true,
    };

    HANDLE nulHandle = CreateFileW(
        L"NUL",
        GENERIC_WRITE | GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        &security,
        OPEN_EXISTING,
        0,
        nullptr
    );
    if(nulHandle == INVALID_HANDLE_VALUE) {
        return co::Result::IO_ERROR;
    }

    STARTUPINFOW startupInfo = {
        .cb = sizeof(STARTUPINFOW),
        .dwFlags = STARTF_USESTDHANDLES,
        .hStdInput = nulHandle
    };

    HANDLE pipeReader = nullptr;
    HANDLE childStdout = nullptr;

    switch(options.outputMode) {
        case co::ProcessOutputMode::INHERIT: {
            startupInfo.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
            startupInfo.hStdError = GetStdHandle(STD_ERROR_HANDLE);
            break;
        }
        case co::ProcessOutputMode::PIPE: {
            if(!CreatePipe(&pipeReader, &childStdout, &security, 0)) {
                CloseHandle(nulHandle);
                return co::Result::IO_ERROR;
            }
            if(!SetHandleInformation(pipeReader, HANDLE_FLAG_INHERIT, 0)) {
                CloseHandle(nulHandle);
                CloseHandle(pipeReader);
                CloseHandle(childStdout);
                return co::Result::IO_ERROR;
            }
            startupInfo.hStdOutput = childStdout;
            startupInfo.hStdError = childStdout;
            break;
        }
        case co::ProcessOutputMode::NULLIFY: {
            startupInfo.hStdOutput = nulHandle;
            startupInfo.hStdError = nulHandle;
            break;
        }
        case co::ProcessOutputMode::REDIRECT: {
            wchar_t* fileName = nullptr;
            CO_CHECK(_utf8ToWide(options.outputRedirectFile, &frame, &fileName));
            for(usize i = 0; fileName[i] != L'\0'; ++i) {
                if(fileName[i] == L'/') fileName[i] = L'\\';
            }
            childStdout = CreateFileW(
                fileName,
                GENERIC_WRITE,
                FILE_SHARE_READ | FILE_SHARE_WRITE,
                &security,
                CREATE_ALWAYS,
                FILE_ATTRIBUTE_NORMAL,
                nullptr
            );
            if(childStdout == INVALID_HANDLE_VALUE) {
                CloseHandle(nulHandle);
                return co::Result::IO_ERROR;
            }
            startupInfo.hStdOutput = childStdout;
            startupInfo.hStdError = childStdout;
            break;
        }
    }

    DWORD createFlags = CREATE_UNICODE_ENVIRONMENT;
    PROCESS_INFORMATION processInfo{};
    if(!CreateProcessW(
        nullptr,
        wdata,
        nullptr,
        nullptr,
        true,
        env == nullptr ? 0 : createFlags,
        env,
        workingDir,
        &startupInfo,
        &processInfo
    )) {
        CloseHandle(nulHandle);
        if(pipeReader) CloseHandle(pipeReader);
        if(childStdout && childStdout != INVALID_HANDLE_VALUE) CloseHandle(childStdout);
        if(*outJobHandle) {
            CloseHandle(*outJobHandle);
            *outJobHandle = nullptr;
        }
        return co::Result::PROCESS_ERROR;
    }

    CloseHandle(nulHandle);
    if(childStdout && childStdout != INVALID_HANDLE_VALUE) CloseHandle(childStdout);
    CloseHandle(processInfo.hThread);

    if(options.killOnClose) {
        if(!AssignProcessToJobObject(*outJobHandle, processInfo.hProcess)) {
            CloseHandle(processInfo.hProcess);
            CloseHandle(pipeReader);
            CloseHandle(*outJobHandle);
            *outJobHandle = nullptr;
            return co::Result::PROCESS_ERROR;
        }
    }

    if(pipeReader) {
        *outStdoutHandle = pipeReader;
    }
    *outHandle = processInfo.hProcess;
    return co::Result::SUCCESS;
}


co::Result _escapeArgument(co::StringView arg, co::StringBuilder* builder) noexcept {

    bool needsEscape = false;
    for(usize i = 0; i < arg.length(); i++) {
        char c = arg[i];
        if(c == ' ' || c == '"') {
            needsEscape = true;
            break;
        }
    }

    if(needsEscape) {
        builder->append('"');
        for(char c : arg) {
            if(c == '"') {
                builder->append('\\').append('"');
            }
            else {
                builder->append(c);
            }
        }
        builder->append('"');
    }
    else {
        return builder->appendChecked(arg);
    }

    return co::Result::SUCCESS;
}

} // namespace



co::StringView co::getHostName() noexcept {


    static usize _length = 0;
    static char _hostName[256]{};

    if(_length == 0) {

        DWORD size = 0;
        GetComputerNameExW(ComputerNamePhysicalDnsHostname, nullptr, &size);
        CO_ASSERT(GetLastError() == ERROR_MORE_DATA);

        co::AllocationFrame frame(co::Arena::threadLocal());
        wchar_t* data = nullptr;
        CO_ASSERT(frame.allocate(&data, size).success());
        CO_ASSERT(GetComputerNameExW(ComputerNamePhysicalDnsHostname, data, &size));

        int utfSize = WideCharToMultiByte(CP_UTF8, 0, data, size, nullptr, 0, nullptr, nullptr);
        CO_ASSERT(utfSize > 0);

        char* utfData = nullptr;
        CO_ASSERT(frame.allocate(&utfData, utfSize).success());
        CO_ASSERT(WideCharToMultiByte(CP_UTF8, 0, data, size, utfData, utfSize, nullptr, nullptr));

        _length = min(255, utfSize);
        memcpy(_hostName, utfData, _length);
        _hostName[_length] = '\0';
    }

    return co::StringView(_hostName, _length, true);
}

co::StringView co::getBinaryPath() noexcept {

    static char* _path{};
    static usize _length = 0;

    if(_length == 0) {

        co::AllocationFrame frame(co::Arena::threadLocal());
        wchar_t* path = nullptr;
        usize allocationLength = MAX_PATH;
        CO_ASSERT(frame.allocate(&path, allocationLength).success());

        DWORD wideLength = 0;
        while(true) {
            wideLength = GetModuleFileNameW(nullptr, path, static_cast<DWORD>(allocationLength));
            if(wideLength == 0) {
                CO_ASSERT(GetLastError() == ERROR_INSUFFICIENT_BUFFER);
            }
            else if(wideLength < allocationLength) {
                break;
            }

            usize prevLength = allocationLength;
            allocationLength *= 2;
            CO_ASSERT(frame.push(nullptr, allocationLength - prevLength).success());
        }

        int utfSize = WideCharToMultiByte(CP_UTF8, 0, path, wideLength, nullptr, 0, nullptr, nullptr);
        CO_ASSERT(utfSize > 0);

        char* utfData = nullptr;
        CO_ASSERT(frame.allocate(&utfData, utfSize).success());
        CO_ASSERT(WideCharToMultiByte(CP_UTF8, 0, path, wideLength, utfData, utfSize, nullptr, nullptr));

        _path = new char[utfSize + 1];
        memcpy(_path, utfData, utfSize);
        _path[utfSize] = '\0';

        _length = static_cast<usize>(utfSize);
    }
    return StringView(_path, _length, true);
}

co::StringView co::getEnv(co::StringView name) noexcept {
    if(name.empty()) return {};

    static union {
        char smallBuffer[256]{};
        char* dynamic;
    } _data;
    static usize _length = 0;

    if(_length > 255) {
        delete[] _data.dynamic;
    }

    co::AllocationFrame frame(co::Arena::threadLocal());

    if(!name.nullTerminated()) {
        co::StringBuilder(frame).append(name).buildNullTerminated(&name);
    }

    _length = GetEnvironmentVariable(name.data(), _data.smallBuffer, 256);
    if(_length == 0) {
        return {};
    }

    char* buf = _data.smallBuffer;

    if(_length > 255) {
        _data.dynamic = new char[_length + 1];
        buf = _data.dynamic;
    }

    GetEnvironmentVariable(name.data(), buf, _length + 1);

    return StringView(buf, _length, true);
}


void co::setEnv(StringView name, StringView value, bool overwrite) noexcept {
    if(name.empty()) return;

    co::AllocationFrame frame(co::Arena::threadLocal());
    if(!name.nullTerminated()) {
        StringBuilder(frame).append(name).buildNullTerminated(&name);
    } 

    if(!overwrite && getEnv(name).length() > 0) return;

    const char* valueData = "";
    if(!value.empty()) {
        if(!value.nullTerminated()) {
            StringBuilder(frame).append(value).buildNullTerminated(&value);
        }
        valueData = value.data();
    }

    SetEnvironmentVariableA(name.data(), valueData);
}


co::ProcessHandle::~ProcessHandle() noexcept {
    if(_bKillOnClose) {
        kill();
    }
    if(_mHandle) {
        CloseHandle(_mHandle);
        _mHandle = nullptr;
    }
    if(_mOutputHandle) {
        CloseHandle(_mOutputHandle);
        _mOutputHandle = nullptr;
    }
    if(_mJobHandle) {
        CloseHandle(_mJobHandle);
        _mJobHandle = nullptr;
    }
}


co::Result co::ProcessHandle::wait(i32* exitCode) const noexcept {
    if(_mHandle == nullptr) {
        return co::Result::UNINITIALIZED;
    }

    DWORD rc = WaitForSingleObject(_mHandle, INFINITE);
    if(rc != WAIT_OBJECT_0) {
        return co::Result::PROCESS_ERROR;
    }

    if(exitCode) {
        DWORD ec = 0;
        GetExitCodeProcess(_mHandle, &ec);

        *exitCode = static_cast<i32>(ec);
    }
    return co::Result::SUCCESS;
}

bool co::ProcessHandle::isRunning() const noexcept {
    if(_mHandle == nullptr) return false;

    DWORD ec;
    if(GetExitCodeProcess(_mHandle, &ec)) {
        return ec == STILL_ACTIVE;
    }

    return false;
}

void co::ProcessHandle::terminate() noexcept {
    if(_mHandle == nullptr) return;
    TerminateProcess(_mHandle, 1);
    WaitForSingleObject(_mHandle, INFINITE);
}

void co::ProcessHandle::kill() noexcept {
    terminate();
}

i32 co::ProcessHandle::getPid() const noexcept {
    if(_mHandle == nullptr) return 0;
    return static_cast<i32>(GetProcessId(_mHandle));
}

co::Reader co::ProcessHandle::stdoutReader() const noexcept {
    if(!captureOutput()) {
        return co::NullStream();
    }
    return co::Reader{
        .impl = _mOutputHandle,
        .pfnRead = co::win::readHandle
    };
}

co::Result co::ProcessHandle::run(StringView commandLine, ProcessHandle* outHandle, const ProcessCreateOptions& options) noexcept {
    if(outHandle == nullptr || commandLine.empty()) {
        return co::Result::INVALID_ARGUMENT;
    }
    co::AllocationFrame frame(co::Arena::threadLocal());
    co::StringView cmd{};
    co::StringBuilder(frame).append("cmd.exe /d /s /c \"").append(commandLine).append('"').build(&cmd);

    return _launchSubprocess(cmd, options, &outHandle->_mHandle, &outHandle->_mOutputHandle, &outHandle->_mJobHandle);
}

co::Result co::ProcessHandle::spawn(StringView path, Span<StringView> args, ProcessHandle* outHandle, const ProcessCreateOptions& options) noexcept {
    if(outHandle == nullptr || path.empty()) {
        return co::Result::INVALID_ARGUMENT;
    }

    co::AllocationFrame frame(co::Arena::threadLocal());
    co::StringView commandLine{};

    co::StringBuilder builder(frame);
    _escapeArgument(path, &builder);

    for(StringView arg : args) {
        if(arg.empty()) {
            builder.append(" \"\"");
        }
        else {
            builder.append(' ');
            _escapeArgument(arg, &builder);
        }
    }

    CO_CHECK(builder.build(&commandLine));

    return _launchSubprocess(commandLine, options, &outHandle->_mHandle, &outHandle->_mOutputHandle, &outHandle->_mJobHandle);
}

co::Result co::ProcessHandle::fromPid(i32 pid, co::ProcessHandle* out) noexcept {
    if(out == nullptr || pid <= 0) {
        return co::Result::INVALID_ARGUMENT;
    }
    HANDLE handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, false, static_cast<DWORD>(pid));
    if(handle == nullptr) {
        return co::Result::PROCESS_ERROR;
    }
    *out = ProcessHandle();
    out->_mHandle = handle;
    return co::Result::SUCCESS;
}

#endif // CO_PLATFORM_WINDOWS
