#pragma once

#include <Cobalt/Core/Types.hpp>
#include <Cobalt/Core/String.hpp>
#include <Cobalt/Core/Result.hpp>
#include <Cobalt/Core/Span.hpp>

#include <Cobalt/Platform/PlatformDefines.hpp>

#include <utility>

#if defined(CO_PLATFORM_LINUX)
#include <sched.h>
#elif defined(CO_PLATFORM_WINDOWS)
#include <Cobalt/Platform/WindowsApi.hpp>
#endif

namespace co {


StringView CO_API getHostName() noexcept;
StringView CO_API getBinaryPath() noexcept;

StringView CO_API getEnv(StringView name) noexcept;
void CO_API setEnv(StringView name, StringView value, bool overwrite=true) noexcept;


enum class ProcessOutputMode {
    INHERIT,
    PIPE,
    NULLIFY,
    REDIRECT
};

struct EnvVar {
    StringView variable;
    StringView value;
};

struct ProcessCreateOptions {
    ProcessOutputMode outputMode;
    StringView outputRedirectFile;
    StringView workingDir;
    bool killOnClose;
    Span<EnvVar> environment;
};


class CO_API ProcessHandle {
public:

    ProcessHandle() noexcept = default;
    ProcessHandle(const ProcessHandle& other) = delete;
    ProcessHandle(ProcessHandle&& other) noexcept :
        _mHandle(other._mHandle),
        _mOutputHandle(other._mOutputHandle),
#if defined(CO_PLATFORM_WINDOWS)
        _mJobHandle(other._mJobHandle),
#endif
        _bKillOnClose(other._bKillOnClose)
    { 
        other._mHandle = 0;
        other._mOutputHandle = 0;
#if defined(CO_PLATFORM_WINDOWS)
        other._mJobHandle = 0;
#endif
        other._bKillOnClose = false;
    }

    ~ProcessHandle() noexcept;

    ProcessHandle& operator=(const ProcessHandle& other) = delete;
    ProcessHandle& operator=(ProcessHandle&& other) noexcept {

        if(&other == this) return *this;

        ProcessHandle temp(std::move(*this));

        _mHandle = other._mHandle;
        _mOutputHandle = other._mOutputHandle;
#if defined(CO_PLATFORM_WINDOWS)
        _mJobHandle = other._mJobHandle;
#endif
        _bKillOnClose = other._bKillOnClose;

        other._mHandle = 0;
        other._mOutputHandle = 0;
#if defined(CO_PLATFORM_WINDOWS)
        other._mJobHandle = 0;
#endif
        other._bKillOnClose = false;

        return *this;
    }

    Result wait(i32* exitCode) const noexcept;
    bool isRunning() const noexcept;

    void terminate() noexcept;
    void kill() noexcept;

    i32 getPid() const noexcept;

    bool captureOutput() const noexcept {
        return _mOutputHandle != 0;
    }
   
    Reader stdoutReader() const noexcept;

    static Result run(StringView commandLine, ProcessHandle* outHandle, const ProcessCreateOptions& options = {}) noexcept;
    static Result spawn(StringView path, Span<StringView> args, ProcessHandle* outHandle, const ProcessCreateOptions& options = {}) noexcept;

    static Result fromPid(i32 pid, ProcessHandle* outHandle) noexcept;

private:

#if defined(CO_PLATFORM_LINUX)
    pid_t _mHandle = 0;
    int _mOutputHandle = 0;
#elif defined(CO_PLATFORM_WINDOWS)
    HANDLE _mHandle = 0;
    HANDLE _mOutputHandle = 0;
    HANDLE _mJobHandle = 0;
#endif
    bool _bKillOnClose = false;
};

} // namespace co
