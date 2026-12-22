#include <gtest/gtest.h>

#include <Cobalt/Platform/Process.hpp>
#include <Cobalt/Platform/Thread.hpp>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>

namespace {

namespace fs = std::filesystem;

class TempDir {
public:
    TempDir() {
        static std::atomic<int> counter{ 0 };
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        const std::string name = "cobalt_proc_test_" + std::to_string(stamp) + "_" + std::to_string(counter.fetch_add(1));
        _path = fs::temp_directory_path() / name;
        fs::remove_all(_path);
        fs::create_directories(_path);
    }

    ~TempDir() {
        std::error_code ec;
        fs::remove_all(_path, ec);
    }

    const fs::path& path() const { return _path; }

    std::string file(const std::string& rel) const {
        return (_path / rel).string();
    }

private:
    fs::path _path;
};

std::string readAll(co::Reader reader) {
    std::string result;
    char buf[256];
    while (true) {
        co::usize n = 0;
        co::Result res = reader.read(buf, sizeof(buf), &n);
        if (res == co::Result::END_OF_STREAM) break;
        if (res.error()) break;
        result.append(buf, n);
    }
    return result;
}

} // namespace

TEST(ProcessTest, DefaultConstructedHandleIsSafe) {
    co::ProcessHandle proc;
    EXPECT_EQ(proc.getPid(), 0);
    EXPECT_FALSE(proc.isRunning());
    EXPECT_FALSE(proc.captureOutput());

    char buf[4]{};
    co::usize read = 99;
    EXPECT_EQ(proc.stdoutReader().read(buf, sizeof(buf), &read), co::Result::END_OF_STREAM);
    EXPECT_EQ(read, 0u);

    proc.terminate();
    proc.kill();

    co::i32 exitCode = 0;
    EXPECT_TRUE(proc.wait(&exitCode).error());
}

TEST(ProcessTest, RunCapturesStdoutAndExitCode) {
    co::ProcessCreateOptions opts{};
    opts.outputMode = co::ProcessOutputMode::PIPE;

    co::ProcessHandle proc;
#if defined(CO_PLATFORM_WINDOWS)
    ASSERT_EQ(co::ProcessHandle::run("<nul set /p =hello process& exit /b 0", &proc, opts), co::Result::SUCCESS);
#else
    ASSERT_EQ(co::ProcessHandle::run("printf 'hello process'", &proc, opts), co::Result::SUCCESS);
#endif
    EXPECT_GT(proc.getPid(), 0);
    EXPECT_TRUE(proc.captureOutput());

    const std::string output = readAll(proc.stdoutReader());
    co::i32 exitCode = -1;
    ASSERT_EQ(proc.wait(&exitCode), co::Result::SUCCESS);
    EXPECT_EQ(exitCode, 0);
    EXPECT_EQ(output, "hello process");
    EXPECT_FALSE(proc.isRunning());
}

TEST(ProcessTest, RunReportsNonZeroExitCode) {
    co::ProcessCreateOptions opts{};
    opts.outputMode = co::ProcessOutputMode::NULLIFY;

    co::ProcessHandle proc;
    ASSERT_EQ(co::ProcessHandle::run("exit 7", &proc, opts), co::Result::SUCCESS);
    EXPECT_FALSE(proc.captureOutput());

    co::i32 exitCode = -1;
    ASSERT_EQ(proc.wait(&exitCode), co::Result::SUCCESS);
    EXPECT_EQ(exitCode, 7);
}

TEST(ProcessTest, SpawnSupportsArgsWorkingDirAndEnvironment) {
    TempDir dir;

    const std::string workDir = dir.path().string();
#if defined(CO_PLATFORM_WINDOWS)
    co::StringView pwdArgs[] = { "/c", "cd" };
    co::ProcessCreateOptions pwdOpts{};
    pwdOpts.outputMode = co::ProcessOutputMode::PIPE;
    pwdOpts.workingDir = workDir.c_str();

    co::ProcessHandle pwdProc;
    ASSERT_EQ(co::ProcessHandle::spawn("cmd.exe", co::Span<co::StringView>(pwdArgs, 2), &pwdProc, pwdOpts), co::Result::SUCCESS);
    const std::string pwdOut = readAll(pwdProc.stdoutReader());
    co::i32 pwdCode = -1;
    ASSERT_EQ(pwdProc.wait(&pwdCode), co::Result::SUCCESS);
    EXPECT_EQ(pwdCode, 0);
    EXPECT_EQ(pwdOut, dir.path().string() + "\r\n");

    const char rawArg[] = "cobalt-argTRAILING";
    co::StringView echoArgs[] = { "/c", "echo", co::StringView(rawArg, 10, false) };
    co::ProcessCreateOptions echoOpts{};
    echoOpts.outputMode = co::ProcessOutputMode::PIPE;

    co::ProcessHandle echoProc;
    ASSERT_EQ(co::ProcessHandle::spawn("cmd.exe", co::Span<co::StringView>(echoArgs, 3), &echoProc, echoOpts), co::Result::SUCCESS);
    const std::string echoOut = readAll(echoProc.stdoutReader());
    co::i32 echoCode = -1;
    ASSERT_EQ(echoProc.wait(&echoCode), co::Result::SUCCESS);
    EXPECT_EQ(echoCode, 0);
    EXPECT_EQ(echoOut, "cobalt-arg\r\n");

    co::EnvVar envVars[] = { { "COBALT_TEST_ENV", "custom_value_123" } };
    co::ProcessCreateOptions envOpts{};
    envOpts.outputMode = co::ProcessOutputMode::PIPE;
    envOpts.environment = co::Span<co::EnvVar>(envVars, 1);

    co::ProcessHandle envProc;
    ASSERT_EQ(co::ProcessHandle::run("<nul set /p =%COBALT_TEST_ENV%& exit /b 0", &envProc, envOpts), co::Result::SUCCESS);
#else
    co::StringView pwdArgs[] = {};
    co::ProcessCreateOptions pwdOpts{};
    pwdOpts.outputMode = co::ProcessOutputMode::PIPE;
    pwdOpts.workingDir = workDir.c_str();

    co::ProcessHandle pwdProc;
    ASSERT_EQ(co::ProcessHandle::spawn("/bin/pwd", co::Span<co::StringView>(pwdArgs, 0), &pwdProc, pwdOpts), co::Result::SUCCESS);
    const std::string pwdOut = readAll(pwdProc.stdoutReader());
    co::i32 pwdCode = -1;
    ASSERT_EQ(pwdProc.wait(&pwdCode), co::Result::SUCCESS);
    EXPECT_EQ(pwdCode, 0);
    EXPECT_EQ(pwdOut, dir.path().string() + "\n");

    const char rawArg[] = "cobalt-argTRAILING";
    co::StringView echoArgs[] = { co::StringView(rawArg, 10, false) };
    co::ProcessCreateOptions echoOpts{};
    echoOpts.outputMode = co::ProcessOutputMode::PIPE;

    co::ProcessHandle echoProc;
    ASSERT_EQ(co::ProcessHandle::spawn("/bin/echo", co::Span<co::StringView>(echoArgs, 1), &echoProc, echoOpts), co::Result::SUCCESS);
    const std::string echoOut = readAll(echoProc.stdoutReader());
    co::i32 echoCode = -1;
    ASSERT_EQ(echoProc.wait(&echoCode), co::Result::SUCCESS);
    EXPECT_EQ(echoCode, 0);
    EXPECT_EQ(echoOut, "cobalt-arg\n");

    co::EnvVar envVars[] = { { "COBALT_TEST_ENV", "custom_value_123" } };
    co::ProcessCreateOptions envOpts{};
    envOpts.outputMode = co::ProcessOutputMode::PIPE;
    envOpts.environment = co::Span<co::EnvVar>(envVars, 1);

    co::ProcessHandle envProc;
    ASSERT_EQ(co::ProcessHandle::run("printf '%s' \"$COBALT_TEST_ENV\"", &envProc, envOpts), co::Result::SUCCESS);
#endif
    const std::string envOut = readAll(envProc.stdoutReader());
    co::i32 envCode = -1;
    ASSERT_EQ(envProc.wait(&envCode), co::Result::SUCCESS);
    EXPECT_EQ(envCode, 0);
    EXPECT_EQ(envOut, "custom_value_123");
}

TEST(ProcessTest, RedirectWritesToReadableFileAndRejectsEmptyPath) {
    TempDir dir;
    const std::string outPath = dir.file("redirect.txt");

    co::ProcessCreateOptions badOpts{};
    badOpts.outputMode = co::ProcessOutputMode::REDIRECT;
    co::ProcessHandle badProc;
    EXPECT_EQ(co::ProcessHandle::run("echo nope", &badProc, badOpts), co::Result::INVALID_ARGUMENT);

    co::ProcessCreateOptions opts{};
    opts.outputMode = co::ProcessOutputMode::REDIRECT;
    opts.outputRedirectFile = outPath.c_str();

    co::ProcessHandle proc;
#if defined(CO_PLATFORM_WINDOWS)
    ASSERT_EQ(co::ProcessHandle::run("<nul set /p =redirected& exit /b 0", &proc, opts), co::Result::SUCCESS);
#else
    ASSERT_EQ(co::ProcessHandle::run("printf 'redirected'", &proc, opts), co::Result::SUCCESS);
#endif
    co::i32 exitCode = -1;
    ASSERT_EQ(proc.wait(&exitCode), co::Result::SUCCESS);
    EXPECT_EQ(exitCode, 0);

    const fs::perms perms = fs::status(outPath).permissions();
    EXPECT_NE(perms & fs::perms::owner_read, fs::perms::none);

    std::ifstream in(outPath);
    std::string contents((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    EXPECT_EQ(contents, "redirected");
}

TEST(ProcessTest, IsRunningTerminateAndKill) {
    co::ProcessCreateOptions opts{};
    opts.outputMode = co::ProcessOutputMode::NULLIFY;

#if defined(CO_PLATFORM_WINDOWS)
    constexpr const char* kSleepCmd = "ping -n 31 127.0.0.1 >nul";
#else
    constexpr const char* kSleepCmd = "sleep 30";
#endif

    co::ProcessHandle proc;
    ASSERT_EQ(co::ProcessHandle::run(kSleepCmd, &proc, opts), co::Result::SUCCESS);
    EXPECT_TRUE(proc.isRunning());
    proc.terminate();

    co::i32 exitCode = 0;
    ASSERT_EQ(proc.wait(&exitCode), co::Result::SUCCESS);
    EXPECT_FALSE(proc.isRunning());

    co::ProcessHandle proc2;
    ASSERT_EQ(co::ProcessHandle::run(kSleepCmd, &proc2, opts), co::Result::SUCCESS);
    EXPECT_TRUE(proc2.isRunning());
    proc2.kill();
    ASSERT_EQ(proc2.wait(&exitCode), co::Result::SUCCESS);
    EXPECT_FALSE(proc2.isRunning());
}

TEST(ProcessTest, KillOnCloseTerminatesChildOnDestruction) {
#if defined(CO_PLATFORM_WINDOWS)
    constexpr const char* kSleepCmd = "ping -n 31 127.0.0.1 >nul";
#else
    constexpr const char* kSleepCmd = "sleep 30";
#endif

    co::i32 childPid = 0;
    {
        co::ProcessCreateOptions opts{};
        opts.outputMode = co::ProcessOutputMode::NULLIFY;
        opts.killOnClose = true;

        co::ProcessHandle proc;
        ASSERT_EQ(co::ProcessHandle::run(kSleepCmd, &proc, opts), co::Result::SUCCESS);
        childPid = proc.getPid();
        ASSERT_GT(childPid, 0);
        EXPECT_TRUE(proc.isRunning());
    }

    // Wait briefly for the OS to reap/terminate the child.
    co::ProcessHandle probe;
    ASSERT_EQ(co::ProcessHandle::fromPid(childPid, &probe), co::Result::SUCCESS);
    for (int i = 0; i < 50; ++i) {
        if (!probe.isRunning()) {
            break;
        }
        co::sleep(10);
    }
    EXPECT_FALSE(probe.isRunning());
}

TEST(ProcessTest, MoveOperationsAndFromPid) {
    co::ProcessCreateOptions opts{};
    opts.outputMode = co::ProcessOutputMode::PIPE;

    co::ProcessHandle first;
#if defined(CO_PLATFORM_WINDOWS)
    ASSERT_EQ(co::ProcessHandle::run("<nul set /p =moved& exit /b 0", &first, opts), co::Result::SUCCESS);
#else
    ASSERT_EQ(co::ProcessHandle::run("printf 'moved'", &first, opts), co::Result::SUCCESS);
#endif
    const co::i32 pid = first.getPid();

    co::ProcessHandle moved(std::move(first));
    EXPECT_EQ(first.getPid(), 0);
    EXPECT_FALSE(first.captureOutput());
    EXPECT_EQ(moved.getPid(), pid);

    co::ProcessHandle second;
    second = std::move(moved);
    EXPECT_EQ(moved.getPid(), 0);
    EXPECT_EQ(readAll(second.stdoutReader()), "moved");

    co::ProcessHandle fromPidHandle;
    ASSERT_EQ(co::ProcessHandle::fromPid(pid, &fromPidHandle), co::Result::SUCCESS);
    EXPECT_EQ(fromPidHandle.getPid(), pid);

    co::i32 exitCode = -1;
    ASSERT_EQ(second.wait(&exitCode), co::Result::SUCCESS);
    EXPECT_EQ(exitCode, 0);
}

TEST(ProcessTest, GetHostNameReturnsValidNullTerminatedName) {
    const co::StringView host = co::getHostName();
    EXPECT_FALSE(host.empty());
    EXPECT_TRUE(host.nullTerminated());
    EXPECT_EQ(std::strlen(host.data()), host.length());

    // Subsequent calls return the cached string.
    const co::StringView again = co::getHostName();
    EXPECT_EQ(again.data(), host.data());
    EXPECT_EQ(again.length(), host.length());
}

TEST(ProcessTest, GetBinaryPathReturnsExecutablePath) {
    const co::StringView path = co::getBinaryPath();
    EXPECT_FALSE(path.empty());
    EXPECT_TRUE(path.nullTerminated());

    const fs::path binPath(std::string(path.data(), path.length()));
    EXPECT_TRUE(binPath.is_absolute());
    EXPECT_TRUE(fs::exists(binPath));
    EXPECT_TRUE(fs::is_regular_file(binPath));

    // Subsequent calls return the cached string.
    const co::StringView again = co::getBinaryPath();
    EXPECT_EQ(again.data(), path.data());
    EXPECT_EQ(again.length(), path.length());
}

TEST(ProcessTest, GetEnvAndSetEnv) {
    static std::atomic<int> counter{ 0 };
    const int id = counter.fetch_add(1);
    const std::string varAStr = "COBALT_TEST_GET_SET_ENV_A_" + std::to_string(id);
    const std::string varBStr = "COBALT_TEST_GET_SET_ENV_B_" + std::to_string(id);
    const char* kVarA = varAStr.c_str();
    const char* kVarB = varBStr.c_str();

    EXPECT_TRUE(co::getEnv("").empty());
    EXPECT_TRUE(co::getEnv(co::StringView()).empty());
    EXPECT_TRUE(co::getEnv(kVarA).empty());

    const std::string namePadded = std::string(kVarA) + "EXTRA";
    co::StringView nameSlice(namePadded.data(), std::strlen(kVarA), false);
    EXPECT_TRUE(co::getEnv(nameSlice).empty());

    co::setEnv(kVarA, "initial");
    EXPECT_EQ(co::getEnv(kVarA), "initial");
    EXPECT_EQ(co::getEnv(nameSlice), "initial");

    // overwrite = false preserves existing value.
    co::setEnv(kVarA, "ignored", false);
    EXPECT_EQ(co::getEnv(kVarA), "initial");

    // overwrite = true (default) replaces existing value.
    co::setEnv(kVarA, "updated");
    EXPECT_EQ(co::getEnv(kVarA), "updated");

    // Non-null-terminated slices for both name and value.
    const std::string varBPadded = std::string(kVarB) + "TRAIL";
    const char valRaw[] = "slice_valGARBAGE";
    co::StringView varBSlice(varBPadded.data(), std::strlen(kVarB), false);
    co::StringView valSlice(valRaw, 9, false);
    co::setEnv(varBSlice, valSlice);
    EXPECT_EQ(co::getEnv(kVarB), "slice_val");

    // Empty value (both null-terminated and non-null-terminated slice).
    co::setEnv(kVarA, "");
    EXPECT_EQ(co::getEnv(kVarA), "");

    const char garbage[] = "SHOULD_NOT_APPEAR";
    co::StringView emptySlice(garbage, 0, false);
    co::setEnv(kVarB, emptySlice);
    EXPECT_EQ(co::getEnv(kVarB), "");

    // Empty name is safely ignored.
    co::setEnv("", "nope");
    co::setEnv(co::StringView(), "nope");
    EXPECT_TRUE(co::getEnv("").empty());
}
