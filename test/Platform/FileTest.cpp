#include <gtest/gtest.h>

#include <Cobalt/Platform/File.hpp>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <limits>
#include <set>
#include <string>
#include <utility>

#if defined(CO_PLATFORM_WINDOWS)
#include <Cobalt/Platform/WindowsApi.hpp>
#endif

namespace {

namespace fs = std::filesystem;

class TempDir {
public:
    TempDir() {
        static std::atomic<int> counter{ 0 };
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        const std::string name = "cobalt_file_test_" + std::to_string(stamp) + "_" + std::to_string(counter.fetch_add(1));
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

} // namespace

TEST(FileTest, PathSeparatorMatchesPlatform) {
#if defined(CO_PLATFORM_LINUX)
    EXPECT_EQ(CO_PATH_SEPARATOR, '/');
#elif defined(CO_PLATFORM_WINDOWS)
    EXPECT_EQ(CO_PATH_SEPARATOR, '\\');
#endif
}

TEST(FileTest, FileExistsAndDeleteFile) {
    TempDir dir;
    const std::string filePath = dir.file("sample.txt");

    EXPECT_FALSE(co::fileExists(""));
    EXPECT_FALSE(co::fileExists(filePath.c_str()));
    EXPECT_EQ(co::deleteFile(""), co::Result::INVALID_ARGUMENT);
    EXPECT_TRUE(co::deleteFile(filePath.c_str()).error());

    co::FileChannel file;
    ASSERT_EQ(co::FileChannel::open(filePath.c_str(), &file, co::FileOpenFlag::WRITE | co::FileOpenFlag::CREATE), co::Result::SUCCESS);
    ASSERT_EQ(file.writer().writeAll("data", 4), co::Result::SUCCESS);

    EXPECT_TRUE(co::fileExists(filePath.c_str()));

    // Non-null-terminated slice.
    const std::string padded = filePath + "XXXX";
    co::StringView slice(padded.data(), filePath.size(), false);
    EXPECT_TRUE(co::fileExists(slice));
    ASSERT_EQ(co::deleteFile(slice), co::Result::SUCCESS);
    EXPECT_FALSE(co::fileExists(filePath.c_str()));
}

TEST(FileTest, MakeDirectoriesCreatesNestedAbsoluteAndRelativePaths) {
    TempDir dir;

    EXPECT_EQ(co::makeDirectories(""), co::Result::INVALID_ARGUMENT);

    const std::string nested = dir.file("a/b/c");
    ASSERT_EQ(co::makeDirectories(nested.c_str()), co::Result::SUCCESS);
    EXPECT_TRUE(fs::is_directory(nested));

    // Calling again on an existing directory succeeds.
    EXPECT_EQ(co::makeDirectories(nested.c_str()), co::Result::SUCCESS);

    // Trailing slash.
    const std::string trailing = dir.file("x/y/");
    ASSERT_EQ(co::makeDirectories(trailing.c_str()), co::Result::SUCCESS);
    EXPECT_TRUE(fs::is_directory(dir.file("x/y")));

    // Non-null-terminated slice.
    const std::string raw = dir.file("p/q/r");
    const std::string padded = raw + "IGNORED";
    co::StringView slice(padded.data(), raw.size(), false);
    ASSERT_EQ(co::makeDirectories(slice), co::Result::SUCCESS);
    EXPECT_TRUE(fs::is_directory(raw));
}

TEST(FileTest, DefaultConstructedChannelIsUninitialized) {
    co::FileChannel channel;
    co::usize pos = 0;
    EXPECT_EQ(channel.offset(&pos), co::Result::UNINITIALIZED);
    EXPECT_EQ(channel.seek(0, co::FileSeekOrigin::BEGIN, &pos), co::Result::UNINITIALIZED);

    char buf[4]{};
    co::usize read = 99;
    EXPECT_EQ(channel.reader().read(buf, sizeof(buf), &read), co::Result::END_OF_STREAM);
    EXPECT_EQ(read, 0u);
    EXPECT_EQ(channel.writer().writeAll("abc", 3), co::Result::SUCCESS);
}

TEST(FileTest, FileChannelOpenValidatesFlagsAndMissingFiles) {
    TempDir dir;
    const std::string missing = dir.file("missing.txt");
    co::FileChannel channel;

    EXPECT_EQ(co::FileChannel::open(missing.c_str(), &channel, static_cast<co::FileOpenFlags>(0)), co::Result::INVALID_ARGUMENT);
    EXPECT_EQ(co::FileChannel::open(missing.c_str(), &channel, co::FileOpenFlag::READ), co::Result::NOT_FOUND);
    EXPECT_EQ(co::FileChannel::open(missing.c_str(), nullptr, co::FileOpenFlag::READ), co::Result::INVALID_ARGUMENT);
}

TEST(FileTest, FileChannelWriteReadSeekOffsetAndAppend) {
    TempDir dir;
    const std::string filePath = dir.file("io.bin");

    {
        co::FileChannel writerChannel;
        ASSERT_EQ(co::FileChannel::open(filePath.c_str(), &writerChannel, co::FileOpenFlag::READ | co::FileOpenFlag::WRITE | co::FileOpenFlag::CREATE), co::Result::SUCCESS);

        ASSERT_EQ(writerChannel.writer().writeAll("hello world", 11), co::Result::SUCCESS);

        co::usize pos = 0;
        ASSERT_EQ(writerChannel.offset(&pos), co::Result::SUCCESS);
        EXPECT_EQ(pos, 11u);

        ASSERT_EQ(writerChannel.seek(0, co::FileSeekOrigin::BEGIN, &pos), co::Result::SUCCESS);
        EXPECT_EQ(pos, 0u);

        char out[11]{};
        ASSERT_EQ(writerChannel.reader().readAll(out, 11), co::Result::SUCCESS);
        EXPECT_EQ(std::string(out, 11), "hello world");

        ASSERT_EQ(writerChannel.seek(-5, co::FileSeekOrigin::END, &pos), co::Result::SUCCESS);
        EXPECT_EQ(pos, 6u);

        char tail[5]{};
        ASSERT_EQ(writerChannel.reader().readAll(tail, 5), co::Result::SUCCESS);
        EXPECT_EQ(std::string(tail, 5), "world");

        ASSERT_EQ(writerChannel.seek(-3, co::FileSeekOrigin::CURRENT, &pos), co::Result::SUCCESS);
        EXPECT_EQ(pos, 8u);

        EXPECT_EQ(writerChannel.seek(-100, co::FileSeekOrigin::BEGIN, &pos), co::Result::IO_ERROR);

        char extra[4]{};
        co::usize count = 99;
        ASSERT_EQ(writerChannel.seek(0, co::FileSeekOrigin::END, &pos), co::Result::SUCCESS);
        EXPECT_EQ(writerChannel.reader().read(extra, sizeof(extra), &count), co::Result::END_OF_STREAM);
    }

    {
        co::FileChannel appendChannel;
        ASSERT_EQ(co::FileChannel::open(filePath.c_str(), &appendChannel, co::FileOpenFlag::WRITE | co::FileOpenFlag::APPEND), co::Result::SUCCESS);
        ASSERT_EQ(appendChannel.writer().writeAll("!", 1), co::Result::SUCCESS);
    }

    {
        const std::string padded = filePath + "TRAIL";
        co::StringView slice(padded.data(), filePath.size(), false);
        co::FileChannel readChannel;
        ASSERT_EQ(co::FileChannel::open(slice, &readChannel, co::FileOpenFlag::READ), co::Result::SUCCESS);

        char out[12]{};
        ASSERT_EQ(readChannel.reader().readAll(out, 12), co::Result::SUCCESS);
        EXPECT_EQ(std::string(out, 12), "hello world!");
    }
}

TEST(FileTest, FileChannelCreateParentsCreatesDirectories) {
    TempDir dir;
    const std::string filePath = dir.file("deep/nested/dir/file.txt");

    co::FileChannel channel;
    ASSERT_EQ(co::FileChannel::open(
                  filePath.c_str(),
                  &channel,
                  co::FileOpenFlag::WRITE | co::FileOpenFlag::CREATE | co::FileOpenFlag::CREATE_PARENTS),
              co::Result::SUCCESS);
    ASSERT_EQ(channel.writer().writeAll("ok", 2), co::Result::SUCCESS);
    EXPECT_TRUE(co::fileExists(filePath.c_str()));
}

TEST(FileTest, FileChannelMoveConstructionAndAssignment) {
    TempDir dir;
    const std::string pathA = dir.file("a.txt");
    const std::string pathB = dir.file("b.txt");

    co::FileChannel a;
    ASSERT_EQ(co::FileChannel::open(pathA.c_str(), &a, co::FileOpenFlag::WRITE | co::FileOpenFlag::CREATE), co::Result::SUCCESS);

    co::FileChannel moved(std::move(a));
    co::usize pos = 0;
    EXPECT_EQ(a.offset(&pos), co::Result::UNINITIALIZED);
    ASSERT_EQ(moved.writer().writeAll("alpha", 5), co::Result::SUCCESS);

    co::FileChannel b;
    ASSERT_EQ(co::FileChannel::open(pathB.c_str(), &b, co::FileOpenFlag::WRITE | co::FileOpenFlag::CREATE), co::Result::SUCCESS);
    b = std::move(moved);
    EXPECT_EQ(moved.offset(&pos), co::Result::UNINITIALIZED);
    ASSERT_EQ(b.writer().writeAll("2", 1), co::Result::SUCCESS);

    co::FileChannel reader;
    ASSERT_EQ(co::FileChannel::open(pathA.c_str(), &reader, co::FileOpenFlag::READ), co::Result::SUCCESS);
    char out[6]{};
    ASSERT_EQ(reader.reader().readAll(out, 6), co::Result::SUCCESS);
    EXPECT_EQ(std::string(out, 6), "alpha2");
}

TEST(FileTest, FolderIteratorDefaultConstructedIsSafe) {
    co::FolderIterator it;
    co::StringView name;
    EXPECT_FALSE(it.next(&name));
}

TEST(FileTest, FolderIteratorEnumeratesEntries) {
    TempDir dir;
    EXPECT_TRUE(co::FolderIterator::create(dir.file("does_not_exist").c_str(), nullptr).error());

    co::FolderIterator missing;
    EXPECT_TRUE(co::FolderIterator::create(dir.file("does_not_exist").c_str(), &missing).error());

    {
        co::FileChannel f1;
        co::FileChannel f2;
        ASSERT_EQ(co::FileChannel::open(dir.file("one.txt").c_str(), &f1, co::FileOpenFlag::WRITE | co::FileOpenFlag::CREATE), co::Result::SUCCESS);
        ASSERT_EQ(co::FileChannel::open(dir.file("two.txt").c_str(), &f2, co::FileOpenFlag::WRITE | co::FileOpenFlag::CREATE), co::Result::SUCCESS);
    }

    const std::string padded = dir.path().string() + "XXX";
    co::StringView slice(padded.data(), dir.path().string().size(), false);

    co::FolderIterator it;
    ASSERT_EQ(co::FolderIterator::create(slice, &it), co::Result::SUCCESS);

    std::set<std::string> entries;
    co::StringView name;
    while (it.next(&name)) {
        entries.emplace(name.data(), name.length());
    }

    EXPECT_TRUE(entries.contains("."));
    EXPECT_TRUE(entries.contains(".."));
    EXPECT_TRUE(entries.contains("one.txt"));
    EXPECT_TRUE(entries.contains("two.txt"));
}

TEST(FileTest, CreateLinkCreatesWorkingSymlink) {
    TempDir dir;
    const std::string target = dir.file("target.txt");
    const std::string linkA = dir.file("link_a.txt");
    const std::string linkB = dir.file("link_b.txt");

    EXPECT_EQ(co::createLink("", linkA.c_str()), co::Result::INVALID_ARGUMENT);
    EXPECT_EQ(co::createLink(target.c_str(), ""), co::Result::INVALID_ARGUMENT);

    {
        co::FileChannel f;
        ASSERT_EQ(co::FileChannel::open(target.c_str(), &f, co::FileOpenFlag::WRITE | co::FileOpenFlag::CREATE), co::Result::SUCCESS);
        ASSERT_EQ(f.writer().writeAll("linked!", 7), co::Result::SUCCESS);
    }

    ASSERT_EQ(co::createLink(target.c_str(), linkA.c_str()), co::Result::SUCCESS);

#if defined(CO_PLATFORM_WINDOWS)
    EXPECT_EQ(fs::hard_link_count(linkA), 2);
#else
    EXPECT_TRUE(fs::is_symlink(linkA));
    EXPECT_EQ(fs::read_symlink(linkA), fs::path(target));
#endif
    {
        co::FileChannel f;
        ASSERT_EQ(co::FileChannel::open(linkA.c_str(), &f, co::FileOpenFlag::READ), co::Result::SUCCESS);
        char buf[7]{};
        ASSERT_EQ(f.reader().readAll(buf, 7), co::Result::SUCCESS);
        EXPECT_EQ(std::string(buf, 7), "linked!");
    }

    // Creating a link at an existing path fails.
    EXPECT_TRUE(co::createLink(target.c_str(), linkA.c_str()).error());

    // Non-null-terminated slices for both target and link path.
    const std::string targetPad = target + "IGNORED";
    const std::string linkBPad = linkB + "IGNORED";
    co::StringView targetSlice(targetPad.data(), target.size(), false);
    co::StringView linkBSlice(linkBPad.data(), linkB.size(), false);
    ASSERT_EQ(co::createLink(targetSlice, linkBSlice), co::Result::SUCCESS);

#if defined(CO_PLATFORM_WINDOWS)
    EXPECT_EQ(fs::hard_link_count(linkB), 3);
#else
    EXPECT_TRUE(fs::is_symlink(linkB));
    EXPECT_EQ(fs::read_symlink(linkB), fs::path(target));
#endif
}

TEST(FileTest, IsExecutableAndSetExecutable) {
    TempDir dir;
    const std::string missing = dir.file("missing.sh");
    const std::string scriptA = dir.file("script_a.sh");
    const std::string scriptB = dir.file("script_b.sh");

    EXPECT_FALSE(co::isExecutable(""));
    EXPECT_EQ(co::setExecutable(""), co::Result::INVALID_ARGUMENT);
    EXPECT_FALSE(co::isExecutable(missing.c_str()));
    EXPECT_TRUE(co::setExecutable(missing.c_str()).error());

    {
        co::FileChannel f;
        ASSERT_EQ(co::FileChannel::open(scriptA.c_str(), &f, co::FileOpenFlag::WRITE | co::FileOpenFlag::CREATE), co::Result::SUCCESS);
        ASSERT_EQ(co::FileChannel::open(scriptB.c_str(), &f, co::FileOpenFlag::WRITE | co::FileOpenFlag::CREATE), co::Result::SUCCESS);
    }

    const fs::perms nonExec = fs::perms::owner_read | fs::perms::owner_write | fs::perms::group_read | fs::perms::others_read;
    fs::permissions(scriptA, nonExec, fs::perm_options::replace);
    fs::permissions(scriptB, nonExec, fs::perm_options::replace);

    EXPECT_FALSE(co::isExecutable(scriptA.c_str()));
    ASSERT_EQ(co::setExecutable(scriptA.c_str()), co::Result::SUCCESS);
    EXPECT_TRUE(co::isExecutable(scriptA.c_str()));
    // Idempotent when already executable.
    EXPECT_EQ(co::setExecutable(scriptA.c_str()), co::Result::SUCCESS);

    // Non-null-terminated slice.
    const std::string padded = scriptB + "EXTRA";
    co::StringView slice(padded.data(), scriptB.size(), false);
    EXPECT_FALSE(co::isExecutable(slice));
    ASSERT_EQ(co::setExecutable(slice), co::Result::SUCCESS);
    EXPECT_TRUE(co::isExecutable(slice));
}

TEST(FileTest, GetAndSetModifyTimeUsesMilliseconds) {
    TempDir dir;
    const std::string missing = dir.file("missing.txt");
    const std::string filePath = dir.file("mtime.txt");

    EXPECT_EQ(co::getModifyTime(""), 0u);
    EXPECT_EQ(co::setModifyTime("", 1700000000000ULL), co::Result::INVALID_ARGUMENT);
    EXPECT_EQ(co::getModifyTime(missing.c_str()), 0u);
    EXPECT_TRUE(co::setModifyTime(missing.c_str(), 1700000000000ULL).error());

    {
        co::FileChannel f;
        ASSERT_EQ(co::FileChannel::open(filePath.c_str(), &f, co::FileOpenFlag::WRITE | co::FileOpenFlag::CREATE), co::Result::SUCCESS);
    }

    const auto nowMs = static_cast<co::u64>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count());
    const co::u64 createdMs = co::getModifyTime(filePath.c_str());
    EXPECT_GT(createdMs, 0u);
    const co::u64 diff = createdMs > nowMs ? createdMs - nowMs : nowMs - createdMs;
    EXPECT_LT(diff, 60000ULL);

    constexpr co::u64 kTimeA = 1700000000123ULL;
    ASSERT_EQ(co::setModifyTime(filePath.c_str(), kTimeA), co::Result::SUCCESS);
    EXPECT_EQ(co::getModifyTime(filePath.c_str()), kTimeA);

    // Non-null-terminated slices with a different millisecond component.
    const std::string padded = filePath + "TRAIL";
    co::StringView slice(padded.data(), filePath.size(), false);
    constexpr co::u64 kTimeB = 1600000000999ULL;
    ASSERT_EQ(co::setModifyTime(slice, kTimeB), co::Result::SUCCESS);
    EXPECT_EQ(co::getModifyTime(slice), kTimeB);
}

TEST(FileTest, WorkingAppDataAndTempDirectories) {
    const co::StringView cwd = co::getWorkingDirectory();
    EXPECT_FALSE(cwd.empty());
    EXPECT_TRUE(cwd.nullTerminated());
    EXPECT_EQ(std::string(cwd.data(), cwd.length()), fs::current_path().string());
    EXPECT_EQ(co::getWorkingDirectory().data(), cwd.data());

    const co::StringView appData = co::getAppDataDirectory();
    EXPECT_FALSE(appData.empty());
    EXPECT_TRUE(appData.nullTerminated());
#if defined(CO_PLATFORM_LINUX)
    const char* xdg = std::getenv("XDG_DATA_HOME");
    const char* home = std::getenv("HOME");
    if (xdg && xdg[0] != '\0') {
        EXPECT_EQ(appData, xdg);
    } else if (home && home[0] != '\0') {
        EXPECT_EQ(std::string(appData.data(), appData.length()), std::string(home) + "/.local/share");
    } else {
        EXPECT_EQ(appData, cwd);
    }
#endif
    EXPECT_EQ(co::getAppDataDirectory().data(), appData.data());

    const co::StringView tempDir = co::getTempDirectory();
    EXPECT_FALSE(tempDir.empty());
    EXPECT_TRUE(tempDir.nullTerminated());
#if defined(CO_PLATFORM_LINUX)
    const char* tmpEnv = std::getenv("TMPDIR");
    if (tmpEnv && tmpEnv[0] != '\0') {
        EXPECT_EQ(tempDir, tmpEnv);
    } else {
        EXPECT_TRUE(fs::is_directory(std::string(tempDir.data(), tempDir.length())));
    }
#else
    EXPECT_TRUE(fs::is_directory(std::string(tempDir.data(), tempDir.length())));
#endif
    EXPECT_EQ(co::getTempDirectory().data(), tempDir.data());
}

TEST(FileTest, GetAndSetOpenFileLimit) {

#if defined(CO_PLATFORM_WINDOWS)
    GTEST_SKIP() << "Changing file limits not supported on Windows";
#else

    co::u64 origCur = 0;
    co::u64 origMax = 0;
    ASSERT_EQ(co::getOpenFileLimit(&origCur, &origMax), co::Result::SUCCESS);
    EXPECT_GT(origCur, 0u);
    EXPECT_GE(origMax, origCur);

    // Null output pointers are tolerated.
    co::u64 onlyCur = 0;
    co::u64 onlyMax = 0;
    EXPECT_EQ(co::getOpenFileLimit(&onlyCur, nullptr), co::Result::SUCCESS);
    EXPECT_EQ(onlyCur, origCur);
    EXPECT_EQ(co::getOpenFileLimit(nullptr, &onlyMax), co::Result::SUCCESS);
    EXPECT_EQ(onlyMax, origMax);
    EXPECT_EQ(co::getOpenFileLimit(nullptr, nullptr), co::Result::SUCCESS);

    struct LimitGuard {
        co::u64 limit;
        ~LimitGuard() {
            co::setOpenFileLimit(limit);
        }
    } guard{ origCur };

    const co::u64 target = origCur > 128u ? origCur - 1u : origCur;
    ASSERT_EQ(co::setOpenFileLimit(target), co::Result::SUCCESS);

    co::u64 afterCur = 0;
    co::u64 afterMax = 0;
    ASSERT_EQ(co::getOpenFileLimit(&afterCur, &afterMax), co::Result::SUCCESS);
    EXPECT_EQ(afterCur, target);
    EXPECT_EQ(afterMax, origMax);

    // Values above maxLimit are clamped to maxLimit.
    const co::u64 aboveMax = origMax < std::numeric_limits<co::u64>::max() ? origMax + 1u : origMax;
    ASSERT_EQ(co::setOpenFileLimit(aboveMax), co::Result::SUCCESS);
    ASSERT_EQ(co::getOpenFileLimit(&afterCur, &afterMax), co::Result::SUCCESS);
    EXPECT_EQ(afterCur, origMax);

#endif
}
