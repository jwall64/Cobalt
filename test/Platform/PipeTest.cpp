#include <gtest/gtest.h>

#include <Cobalt/Platform/Pipe.hpp>

#include <string>
#include <thread>

TEST(PipeTest, DefaultConstructedPipeClosesSafely) {
    co::Pipe pipe;
    pipe.closeWriter();
    pipe.close();
    pipe.close();
}

TEST(PipeTest, CreateValidatesNullOutPointer) {
    EXPECT_EQ(co::Pipe::create(nullptr), co::Result::INVALID_ARGUMENT);
}

TEST(PipeTest, WriteReadAndImplicitConversions) {
    co::Pipe pipe;
    ASSERT_EQ(co::Pipe::create(&pipe), co::Result::SUCCESS);

    co::Writer writer = pipe;
    co::Reader reader = pipe;

    const std::string message = "hello through pipe";
    ASSERT_EQ(writer.writeAll(message.data(), message.size()), co::Result::SUCCESS);

    char buf[64]{};
    co::usize bytesRead = 0;
    ASSERT_EQ(reader.read(buf, sizeof(buf), &bytesRead), co::Result::SUCCESS);
    EXPECT_EQ(std::string(buf, bytesRead), message);

    pipe.closeWriter();

    bytesRead = 99;
    EXPECT_EQ(reader.read(buf, sizeof(buf), &bytesRead), co::Result::END_OF_STREAM);
    EXPECT_EQ(bytesRead, 0u);
}

TEST(PipeTest, DoubleCloseDoesNotCloseUnrelatedFd) {
    co::Pipe pipe;
    ASSERT_EQ(co::Pipe::create(&pipe), co::Result::SUCCESS);
    pipe.closeWriter();
    pipe.close();

    // Open a fresh pipe whose handles may reuse the closed pipe handle values.
    co::Pipe sentinel;
    ASSERT_EQ(co::Pipe::create(&sentinel), co::Result::SUCCESS);

    // Calling close/closeWriter again must not touch the reused handles.
    pipe.closeWriter();
    pipe.close();

    ASSERT_EQ(sentinel.writer().writeAll("ok", 2), co::Result::SUCCESS);
    char buf[2]{};
    ASSERT_EQ(sentinel.reader().readAll(buf, 2), co::Result::SUCCESS);
    EXPECT_EQ(std::string(buf, 2), "ok");
}

TEST(PipeTest, TransfersLargePayloadAcrossThreads) {
    co::Pipe pipe;
    ASSERT_EQ(co::Pipe::create(&pipe), co::Result::SUCCESS);

    const std::size_t totalSize = 128 * 1024;
    std::string expected;
    expected.reserve(totalSize);
    for (std::size_t i = 0; i < totalSize; ++i) {
        expected.push_back(static_cast<char>('a' + (i % 26)));
    }

    std::thread writerThread([&]() {
        EXPECT_EQ(pipe.writer().writeAll(expected.data(), expected.size()), co::Result::SUCCESS);
        pipe.closeWriter();
    });

    std::string received;
    char buf[4096];
    while (true) {
        co::usize n = 0;
        co::Result res = pipe.reader().read(buf, sizeof(buf), &n);
        if (res == co::Result::END_OF_STREAM) break;
        ASSERT_EQ(res, co::Result::SUCCESS);
        received.append(buf, n);
    }

    writerThread.join();
    EXPECT_EQ(received, expected);
}
