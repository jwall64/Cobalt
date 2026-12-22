#include <Cobalt/Platform/PlatformDefines.hpp>
#ifdef CO_PLATFORM_LINUX

#include <Cobalt/Platform/Process.hpp>
#include <Cobalt/Utility/StringBuilder.hpp>

#include "LinuxUtil.hpp"

#include <cstdlib>

#include <fcntl.h>
#include <unistd.h>
#include <poll.h>
#include <limits.h>

#include <linux/limits.h>
#include <sys/wait.h>
#include <sys/syscall.h>
#include <sys/prctl.h>


co::StringView co::getHostName() noexcept {
    static char hostname[HOST_NAME_MAX];
    static StringView out = {};
    if(out.length() == 0) {
        gethostname(hostname, HOST_NAME_MAX-1);
        out = hostname;
    }
    return out;
}

co::StringView co::getEnv(co::StringView name) noexcept {
    const char* value;
    if(name.nullTerminated()) {
        value = ::getenv(name.data());
    } else {
        co::StringView data;
        co::AllocationFrame frame(co::Arena::threadLocal());
        if(co::StringBuilder::nullTerminate(name, &data, &frame).error()) return "";
        value = ::getenv(data.data());
    }
    if(value) return co::StringView(value);
    return {};
}


void co::setEnv(StringView name, StringView value, bool overwrite) noexcept {
    co::AllocationFrame frame(co::Arena::threadLocal());
    if(!name.nullTerminated()) {
        StringBuilder(frame).append(name).buildNullTerminated(&name);
    } 
    if(!value.nullTerminated()) {
        StringBuilder(frame).append(value).buildNullTerminated(&value);
    }
    setenv(name.data(), value.data(), overwrite ? 1 : 0);
}


co::StringView co::getBinaryPath() noexcept {
    static char _path[PATH_MAX]{};
    static StringView _out;
    if(_out.empty()) {
        ssize_t len = ::readlink("/proc/self/exe", _path, PATH_MAX - 1);
        CO_ASSERT(len != -1);

        _path[len] = '\0';
        _out = StringView(_path, len, true);
    }
    return _out;
}



co::ProcessHandle::~ProcessHandle() noexcept {
    if(_bKillOnClose && _mHandle != 0) {
        kill();
        waitpid(_mHandle, nullptr, 0);
    }
    _mHandle = 0;
    if(captureOutput()) {
        close(_mOutputHandle);
        _mOutputHandle = 0;
    }
    _bKillOnClose = false;
}


co::Result co::ProcessHandle::wait(i32* exitCode) const noexcept {
    if(_mHandle == 0) {
        return co::Result::UNINITIALIZED;
    }

    int status = 0;
    if(waitpid(_mHandle, &status, 0) == -1) {
        return co::Result::PROCESS_ERROR;
    }
    if(exitCode) {
        if(WIFEXITED(status)) {
            *exitCode = WEXITSTATUS(status);
        } else if(WIFSIGNALED(status)) {
            *exitCode = -WTERMSIG(status);
        } else {
            *exitCode = status;
        }
    }
    return co::Result::SUCCESS;
}

bool co::ProcessHandle::isRunning() const noexcept {
    if(_mHandle == 0) return false;

    return waitpid(_mHandle, nullptr, WNOHANG) == 0;
}

void co::ProcessHandle::terminate() noexcept {
    if(_mHandle == 0) return;
    ::kill(_mHandle, SIGTERM);
}

void co::ProcessHandle::kill() noexcept {
    if(_mHandle == 0) return;
    ::kill(_mHandle, SIGKILL);
}

i32 co::ProcessHandle::getPid() const noexcept {
    return static_cast<i32>(_mHandle);
}

co::Reader co::ProcessHandle::stdoutReader() const noexcept {
    if(!captureOutput()) {
        return co::NullStream();
    }
    return co::Reader{
        .impl = reinterpret_cast<void*>(static_cast<intptr_t>(_mOutputHandle)),
        .pfnRead = co::linux::readFd
    };
}

co::Result co::ProcessHandle::run(StringView commandLine, ProcessHandle* outHandle, const ProcessCreateOptions& options) noexcept {
    co::Array<StringView, 2> args = {
        "-c",
        commandLine
    };
    return spawn("/bin/sh", args, outHandle, options);
}

co::Result co::ProcessHandle::spawn(StringView path, Span<StringView> args, ProcessHandle* outHandle, const ProcessCreateOptions& options) noexcept {
    if(outHandle == nullptr || path.empty()) {
        return co::Result::INVALID_ARGUMENT;
    }

    int pipefd[2]{};
    if(options.outputMode == ProcessOutputMode::PIPE) {
        if(pipe(pipefd) == -1) {
            return co::Result::PROCESS_ERROR;
        }
    } else if(options.outputMode == ProcessOutputMode::REDIRECT) {
        if(options.outputRedirectFile.empty() || options.outputRedirectFile.length() + 1 >= PATH_MAX) {
            return co::Result::INVALID_ARGUMENT;
        }
    }

    pid_t pid = fork();
    if(pid == -1) {
        if(options.outputMode == ProcessOutputMode::PIPE) {
            close(pipefd[0]);
            close(pipefd[1]);
        }
        return co::Result::PROCESS_ERROR;
    }

    if(pid == 0) {

        if(options.killOnClose) {
            if(prctl(PR_SET_PDEATHSIG, SIGKILL) == -1) {
                _exit(1);
            }
        }

        if(!options.workingDir.empty()) {

            co::AllocationFrame frame(co::Arena::threadLocal());
            co::StringView workDir;
            if(co::StringBuilder::nullTerminate(options.workingDir, &workDir, &frame).error()) {
                _exit(1);
            }

            if(chdir(workDir.data()) != 0) {
                _exit(1);
            }
        }

        // Handle standard IO
        int nullfd = open("/dev/null", O_RDWR);
        if(nullfd == -1) {
            _exit(1);
        }
        if(dup2(nullfd, STDIN_FILENO) == -1) {
            close(nullfd);
            _exit(1);
        }

        switch(options.outputMode) {
            case ProcessOutputMode::PIPE: {
                if(dup2(pipefd[1], STDOUT_FILENO) == -1 || dup2(pipefd[1], STDERR_FILENO) == -1) {
                    close(nullfd);
                    close(pipefd[0]);
                    close(pipefd[1]);
                    _exit(1);
                }
                close(pipefd[0]);
                close(pipefd[1]);
                break;
            }
            case ProcessOutputMode::NULLIFY: {
                if(dup2(nullfd, STDOUT_FILENO) == -1 || dup2(nullfd, STDERR_FILENO) == -1) {
                    close(nullfd);
                    _exit(1);
                }
                break;
            }
            case ProcessOutputMode::REDIRECT: {
                char nullPath[PATH_MAX];
                memcpy(nullPath, options.outputRedirectFile.data(), options.outputRedirectFile.length());
                nullPath[options.outputRedirectFile.length()] = '\0';

                int fd = ::open(nullPath, O_WRONLY | O_CREAT | O_TRUNC, 0644);
                if(fd == -1) {
                    close(nullfd);
                    _exit(1);
                }

                if(dup2(fd, STDOUT_FILENO) == -1 || dup2(fd, STDERR_FILENO) == -1) {
                    close(fd);
                    close(nullfd);
                    _exit(1);
                }
                close(fd);
                break;
            }
            case ProcessOutputMode::INHERIT:
            default:
                break;
        }

        close(nullfd);

        // Start the process
        co::AllocationFrame frame = co::AllocationFrame(co::Arena::threadLocal());

        char** argv;
        if(frame.allocate(&argv, args.length() + 2).error()) {
            _exit(1);
        }

        if(frame.allocate(&argv[0], path.length() + 1).error()) {
            _exit(1);
        }
        memcpy(argv[0], path.data(), path.length());
        argv[0][path.length()] = '\0';

        for(usize i = 0; i < args.length(); i++) {
            if(frame.allocate(&argv[i + 1], args[i].length() + 1).error()) {
                _exit(1);
            }

            memcpy(argv[i + 1], args[i].data(), args[i].length());
            argv[i + 1][args[i].length()] = '\0';
        }
        argv[args.length() + 1] = nullptr;


        char** env;
        if(options.environment.length() == 0) {
            env = environ;
        } else {

            usize existingVars = 0;
            while(environ && environ[existingVars]) {
                existingVars++;
            }

            usize numVars = existingVars + options.environment.length();

            if(frame.allocate(&env, numVars + 1).error()) {
                _exit(1);
            }
            for(usize i = 0; i < options.environment.length(); i++) {

                StringView key = options.environment[i].variable;
                StringView value = options.environment[i].value;
                usize bufLen = key.length() + 1 + value.length() + 1;

                if(frame.allocate(&env[i], bufLen).error()) {
                    _exit(1);
                }

                memcpy(env[i], key.data(), key.length());
                env[i][key.length()] = '=';
                memcpy(env[i] + key.length() + 1, value.data(), value.length());
                env[i][bufLen - 1] = '\0';
            }

            if(existingVars > 0) {
                memcpy(env + options.environment.length(), environ, sizeof(char*) * existingVars);
            }

            env[numVars] = nullptr;
        }

        if(execve(argv[0], argv, env) != 0) {
            _exit(1);
        }

    } else {

        // Parent process
        ProcessHandle handle;
        handle._mHandle = pid;
        handle._bKillOnClose = options.killOnClose;
        if(options.outputMode == ProcessOutputMode::PIPE) {
            handle._mOutputHandle = pipefd[0];
            ::close(pipefd[1]);
        }
        *outHandle = std::move(handle);
    }

    return Result::SUCCESS;
}

co::Result co::ProcessHandle::fromPid(i32 pid, co::ProcessHandle* out) noexcept {
    if(out == nullptr) return co::Result::INVALID_ARGUMENT;
    ProcessHandle handle;
    handle._mHandle = pid;
    *out = std::move(handle);
    return co::Result::SUCCESS;
}

#endif
