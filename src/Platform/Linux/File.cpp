
#include <Cobalt/Platform/PlatformDefines.hpp>
#ifdef CO_PLATFORM_LINUX

#include <Cobalt/Core/Stream.hpp>
#include <Cobalt/Platform/Allocator.hpp>
#include <Cobalt/Platform/File.hpp>
#include <Cobalt/Utility/StringBuilder.hpp>

#include "LinuxUtil.hpp"

#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
#include <limits.h>
#include <sys/types.h>
#include <arpa/inet.h>
#include <dirent.h>
#include <errno.h>
#include <stdlib.h>
#include <sys/resource.h>


namespace {

char gCwd[PATH_MAX];
char gDataDir[PATH_MAX];
char gTempDir[PATH_MAX];

}

bool co::fileExists(StringView path) noexcept {

    if(path.length() == 0) return false;

    AllocationFrame frame(Arena::threadLocal());
    if(!path.nullTerminated()) {
        StringBuilder::nullTerminate(path, &path, &frame);
    }
    return access(path.data(), F_OK) == 0;
}


co::Result co::deleteFile(StringView path) noexcept {

    if(path.length() == 0) return co::Result::INVALID_ARGUMENT;


    AllocationFrame frame(Arena::threadLocal());
    if(!path.nullTerminated()) {
        StringBuilder::nullTerminate(path, &path, &frame);
    }

    int rc = unlink(path.data()); 

    if(rc != 0) return co::Result::IO_ERROR;
    return co::Result::SUCCESS;
}


co::Result co::createLink(StringView target, StringView path) noexcept {

    if(target.length() == 0 || path.length() == 0) return co::Result::INVALID_ARGUMENT;

    AllocationFrame frame(co::Arena::threadLocal());

    if(!target.nullTerminated()) {
        CO_CHECK(StringBuilder::nullTerminate(target, &target, &frame));
    }
    if(!path.nullTerminated()) {
        CO_CHECK(StringBuilder::nullTerminate(path, &path, &frame));
    }

    int rc = symlink(target.data(), path.data());
    if(rc != 0) return co::Result::OS_ERROR;

    return co::Result::SUCCESS;

}


bool co::isExecutable(StringView path) noexcept {
    if(path.length() == 0) return false;

    if(!path.nullTerminated()) {
        AllocationFrame frame(co::Arena::threadLocal());
        if(StringBuilder::nullTerminate(path, &path, &frame).error()) {
            return false;
        }
        return access(path.data(), X_OK) == 0;
    }

    return access(path.data(), X_OK) == 0;
}

co::Result co::setExecutable(StringView path) noexcept {

    if(path.length() == 0) return co::Result::INVALID_ARGUMENT;

    auto _doSet = [](const char* zPath) -> Result {
        if(access(zPath, X_OK) == 0) return co::Result::SUCCESS;

        struct stat fileStat{};
        if(stat(zPath, &fileStat) != 0) return co::Result::OS_ERROR;
        int mode = fileStat.st_mode & 0777;

        if(chmod(zPath, mode | 0100) != 0) return co::Result::OS_ERROR;
        return co::Result::SUCCESS;
    };

    if(!path.nullTerminated()) {
        AllocationFrame frame(co::Arena::threadLocal());
        CO_CHECK(StringBuilder::nullTerminate(path, &path, &frame));
        return _doSet(path.data());
    }
    
    return _doSet(path.data());
}


u64 co::getModifyTime(StringView path) noexcept {

    if(path.length() == 0) return 0;

    auto toMillis = [](const struct stat& st) -> u64 {
        return static_cast<u64>(st.st_mtim.tv_sec) * 1000ULL + static_cast<u64>(st.st_mtim.tv_nsec) / 1000000ULL;
    };

    struct stat fileStat{};

    if(path.nullTerminated()) {

        if(stat(path.data(), &fileStat) != 0) return 0;
        return toMillis(fileStat);

    } else {

        AllocationFrame frame(co::Arena::threadLocal());
        if(StringBuilder::nullTerminate(path, &path, &frame).error()) {
            return 0;
        }

        if(stat(path.data(), &fileStat) != 0) return 0;
        return toMillis(fileStat);
    }
}

co::Result co::setModifyTime(StringView path, u64 modifyTime) noexcept {

    if(path.length() == 0) return co::Result::INVALID_ARGUMENT;

    struct timespec times[2]{};
    times[0].tv_nsec = UTIME_OMIT;

    times[1].tv_sec = static_cast<time_t>(modifyTime / 1000ULL);
    times[1].tv_nsec = static_cast<long>((modifyTime % 1000ULL) * 1000000ULL);

    if(!path.nullTerminated()) {
        AllocationFrame frame(co::Arena::threadLocal());
        CO_CHECK(StringBuilder::nullTerminate(path, &path, &frame));
        if(utimensat(AT_FDCWD, path.data(), times, 0) == -1) return co::Result::OS_ERROR;
    } else {
        if(utimensat(AT_FDCWD, path.data(), times, 0) == -1) return co::Result::OS_ERROR;
    }

    return co::Result::SUCCESS;
}


co::Result co::makeDirectories(StringView path) noexcept {

    if(path.length() == 0) return co::Result::INVALID_ARGUMENT;

    AllocationFrame frame(Arena::threadLocal());
    char* pathBegin = static_cast<char*>(frame.end());

    usize index = 0;
    while(index < path.length()) {

        usize slashIndex = 0;
        Result rc = path.findFirst('/', &slashIndex, index);
        if(rc.error() && rc != co::Result::NOT_FOUND) {
            return rc;
        }
        if(rc == co::Result::NOT_FOUND) {
            slashIndex = path.length();
        } else if(slashIndex == 0) {
            index = 1;
            char* firstSlash = nullptr;
            frame.allocate(&firstSlash);
            *firstSlash = '/';
            continue;
        }

        if(slashIndex > 0) {
            char* data{};

            usize partLen = slashIndex - index;

            CO_CHECK(frame.allocate(&data, partLen + 1));

            memcpy(data, path.data() + index, partLen);
            pathBegin[slashIndex] = '\0';

            if(::mkdir(pathBegin, 0775) == -1) {
                if(errno != EEXIST) {
                    co::log(co::LogLevel::ERROR, "Could not mkdir! ", errno);
                    return co::Result::IO_ERROR;
                }
            }

            pathBegin[slashIndex] = '/';
        }

        index = slashIndex + 1;
    }

    return co::Result::SUCCESS;
}

co::StringView co::getWorkingDirectory() noexcept {
    if(gCwd[0] == '\0') {
        CO_ASSERT(getcwd(gCwd, PATH_MAX) != nullptr);
    }
    return StringView(gCwd);
}

co::StringView co::getAppDataDirectory() noexcept {
    if(gDataDir[0] == '\0') {

        const char* xdgDataHome = getenv("XDG_DATA_HOME");
        if(xdgDataHome && xdgDataHome[0] != '\0') {
            strlcpy(gDataDir, xdgDataHome, PATH_MAX);
        } else {
            const char* home = getenv("HOME");
            if(home && home[0] != '\0') {
                CO_WARN("XDG_DATA_HOME is not set, falling back to $HOME/.local/share");
                strlcpy(gDataDir, home, PATH_MAX);
                strlcat(gDataDir, "/.local/share", PATH_MAX);
            } else {
                CO_WARN("Neither $XDG_DATA_HOME nor $HOME is not set, falling back to working directory!");
                CO_ASSERT(getcwd(gDataDir, PATH_MAX) != nullptr);
            }
        }
    }
    return StringView(gDataDir);
}

co::StringView co::getTempDirectory() noexcept { 
    if(gTempDir[0] == '\0') {
        const char* tempEnv = getenv("TMPDIR");
        if(tempEnv && tempEnv[0] != '\0') {
            strlcpy(gTempDir, tempEnv, PATH_MAX);
        } else {
#ifdef P_tmpdir
            strlcpy(gTempDir, P_tmpdir, PATH_MAX);
#else
            strlcpy(gTempDir, "/tmp", PATH_MAX);
#endif
        }
    }
    return StringView(gTempDir);
}

co::Result co::getOpenFileLimit(u64* currentLimit, u64* maxLimit) noexcept {
    struct rlimit limit;
    if(getrlimit(RLIMIT_NOFILE, &limit) == 0) {
        if(currentLimit) *currentLimit = limit.rlim_cur;
        if(maxLimit) *maxLimit = limit.rlim_max;
        return co::Result::SUCCESS;
    } else {
        return co::Result::OS_ERROR;
    }
}

co::Result co::setOpenFileLimit(u64 limit) noexcept {

    struct rlimit rlimit;
    if(getrlimit(RLIMIT_NOFILE, &rlimit) == -1) {
        return co::Result::OS_ERROR;
    }

    rlimit.rlim_cur = co::min(limit, rlimit.rlim_max);

    if(setrlimit(RLIMIT_NOFILE, &rlimit) == -1) {
        co::log(co::LogLevel::ERROR, "Could not setrlimit! ", errno);
        return co::Result::OS_ERROR;
    }
    return co::Result::SUCCESS;
}


co::Writer co::FileChannel::writer() noexcept {
    if(_mHandle == 0) return NullStream();
    return {
        .impl = reinterpret_cast<void*>(static_cast<intptr_t>(_mHandle)),
        .pfnWrite = co::linux::writeFd
    };
}

co::Reader co::FileChannel::reader() noexcept {
    if(_mHandle == 0) return NullStream();
    return {
        .impl = reinterpret_cast<void*>(static_cast<intptr_t>(_mHandle)),
        .pfnRead = co::linux::readFd
    };
}

co::Result co::FileChannel::seek(isize offset, FileSeekOrigin origin, usize* outOffset) noexcept {
    if(_mHandle == 0) {    
        return co::Result::UNINITIALIZED;
    }
    int whence = SEEK_SET;
    switch(origin) {
        case FileSeekOrigin::BEGIN:
            whence = SEEK_SET;
            break;
        case FileSeekOrigin::CURRENT:
            whence = SEEK_CUR;
            break;
        case FileSeekOrigin::END:
            whence = SEEK_END;
            break;
    }

    off_t result = ::lseek(_mHandle, static_cast<off_t>(offset), whence);
    if(result < 0) {
        return co::Result::IO_ERROR;
    }
    if(outOffset) {
        *outOffset = static_cast<usize>(result);
    }

    return co::Result::SUCCESS;
}

co::Result co::FileChannel::offset(usize* outOffset) noexcept {
    if(_mHandle == 0) {    
        return co::Result::UNINITIALIZED;
    }

    off_t current = ::lseek(_mHandle, 0, SEEK_CUR);
    if(current < 0) {
        return co::Result::IO_ERROR;
    }
    if(outOffset) {
        *outOffset = static_cast<usize>(current);
    }
    return co::Result::SUCCESS;
}

co::Result co::FileChannel::open(StringView path, FileChannel* outChannel, FileOpenFlags flags) noexcept {
    if(outChannel == nullptr || path.length() == 0) {
        return co::Result::INVALID_ARGUMENT;
    }

    int openFlags = 0;

    if(flags & FileOpenFlag::READ && flags & FileOpenFlag::WRITE) {
        openFlags |= O_RDWR;
    } else if(flags & FileOpenFlag::READ) {
        openFlags |= O_RDONLY;
    } else if(flags & FileOpenFlag::WRITE) {
        openFlags |= O_WRONLY;    
    } else {
        return co::Result::INVALID_ARGUMENT;
    }

    if(flags & FileOpenFlag::CREATE) {
        openFlags |= O_CREAT;

        if(flags & FileOpenFlag::CREATE_PARENTS) {
            usize last = 0;
            Result findRes = path.findLast('/', &last);
            if(findRes.success() && last > 0) {
                CO_CHECK(makeDirectories(path.slice(0, last)));
            }
        }
    }
    if(flags & FileOpenFlag::APPEND) {
        openFlags |= O_APPEND;
    }

    int fd;
    if(path.nullTerminated()) {
        fd = ::open(path.data(), openFlags, 0644);
    } else {

        co::AllocationFrame frame(co::Arena::threadLocal());
        StringView nullTerminatedPath{};
        CO_CHECK(co::StringBuilder::nullTerminate(path, &nullTerminatedPath, &frame));
        fd = ::open(nullTerminatedPath.data(), openFlags, 0644);
    }   

    if(fd < 0) {
        CO_DEBUG("Failed to open file: ", path, " (", errno, ")");

        switch(errno) {
            case ENOENT: return co::Result::NOT_FOUND;
            case EMFILE: return co::Result::TOO_MANY_OPEN_FILES;
            default: return co::Result::IO_ERROR;
        }
    }

    if(outChannel->_mHandle != 0) {
        outChannel->_close();
    }
    outChannel->_mHandle = fd;
    return co::Result::SUCCESS;
}

void co::FileChannel::_close() noexcept {
    ::close(_mHandle);
}



bool co::FolderIterator::next(StringView* name) noexcept {
    if(_pHandle == nullptr || name == nullptr) return false;

    struct dirent* entry = ::readdir(static_cast<DIR*>(_pHandle));
    if(entry == nullptr) return false;

    *name = entry->d_name;
    return true;
}


void co::FolderIterator::_close() noexcept {
    if(_pHandle != nullptr) {
        ::closedir(static_cast<DIR*>(_pHandle));
        _pHandle = nullptr;
    }
}


co::Result co::FolderIterator::create(StringView path, FolderIterator* outIterator) noexcept {
    if(outIterator == nullptr || path.length() == 0) {
        return co::Result::INVALID_ARGUMENT;
    }

    co::AllocationFrame frame(co::Arena::threadLocal());
    co::StringView nullPath{};
    CO_CHECK(co::StringBuilder(frame).append(path).buildNullTerminated(&nullPath));

    DIR* handle = ::opendir(nullPath.data());
    if(handle == nullptr) {
        return co::Result::IO_ERROR;
    }

    outIterator->_close();
    outIterator->_pHandle = handle;
    return co::Result::SUCCESS;
}


#endif // CO_PLATFORM_LINUX
