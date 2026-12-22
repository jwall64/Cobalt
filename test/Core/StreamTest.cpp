#include "TestWriter.hpp"

#include <gtest/gtest.h>

#include <Cobalt/Core/Math.hpp>
#include <Cobalt/Core/Stream.hpp>
#include <Cobalt/Core/String.hpp>

#include <cstring>
#include <limits>
#include <string>

namespace {

struct PartialWriter {
    co::usize maxChunk;
    co::usize calls = 0;

    static co::Result write(void* impl, const void*, co::usize length, co::usize* bytesWritten) noexcept {
        auto* self = static_cast<PartialWriter*>(impl);
        ++self->calls;
        const co::usize chunk = co::min(length, self->maxChunk);
        if (bytesWritten) {
            *bytesWritten = chunk;
        }
        return co::Result::SUCCESS;
    }

    co::Writer writer() noexcept {
        return co::Writer{ this, &write };
    }
};

struct FailingWriter {
    co::Result error = co::Result::IO_ERROR;

    static co::Result write(void* impl, const void*, co::usize, co::usize* bytesWritten) noexcept {
        auto* self = static_cast<FailingWriter*>(impl);
        if (bytesWritten) {
            *bytesWritten = 0;
        }
        return self->error;
    }

    co::Writer writer() noexcept {
        return co::Writer{ this, &write };
    }
};

struct FakeReader {
    std::string data;
    co::usize position = 0;
    co::usize maxChunk = static_cast<co::usize>(-1);

    static co::Result read(void* impl, void* out, co::usize length, co::usize* bytesRead) noexcept {
        auto* self = static_cast<FakeReader*>(impl);
        const co::usize remaining = self->data.size() - self->position;
        const co::usize chunk = co::min(length, co::min(remaining, self->maxChunk));
        if (chunk > 0) {
            std::memcpy(out, self->data.data() + self->position, chunk);
        }
        self->position += chunk;
        if (bytesRead) {
            *bytesRead = chunk;
        }
        return chunk == 0 ? co::Result::END_OF_STREAM : co::Result::SUCCESS;
    }

    co::Reader reader() noexcept {
        return co::Reader{ this, &read };
    }
};

/** Reader that returns END_OF_STREAM together with its final chunk of data. */
struct EosWithDataReader {
    std::string data;
    co::usize position = 0;

    static co::Result read(void* impl, void* out, co::usize length, co::usize* bytesRead) noexcept {
        auto* self = static_cast<EosWithDataReader*>(impl);
        const co::usize remaining = self->data.size() - self->position;
        const co::usize chunk = co::min(length, remaining);
        if (chunk > 0) {
            std::memcpy(out, self->data.data() + self->position, chunk);
        }
        self->position += chunk;
        if (bytesRead) {
            *bytesRead = chunk;
        }
        return co::Result::END_OF_STREAM;
    }

    co::Reader reader() noexcept {
        return co::Reader{ this, &read };
    }
};

template<typename Fn>
std::string render(Fn&& fn) {
    co_test::StringWriter writer;
    const co::Result result = fn(writer.writer());
    EXPECT_EQ(result, co::Result::SUCCESS);
    return writer.output;
}

std::string writeIntText(co::i64 value) {
    return render([value](co::Writer writer) { return co::writeInt(value, writer); });
}

std::string writeUintText(co::u64 value) {
    return render([value](co::Writer writer) { return co::writeUint(value, writer); });
}

std::string writeFloatText(co::f64 value, co::u8 precision = 15) {
    return render([value, precision](co::Writer writer) { return co::writeFloat(value, writer, precision); });
}

std::string writeHexText(co::u64 value, co::u8 minDigits = 0, bool lower = false) {
    return render([value, minDigits, lower](co::Writer writer) { return co::writeHex(value, writer, minDigits, lower); });
}

template<typename T>
std::string writeValue(T value) {
    return render([value](co::Writer writer) { return co::write(value, writer); });
}

} // namespace

TEST(StreamTest, BufferStreamWritesAndReads) {
    co::u8 storage[16]{};
    co::BufferStream stream(storage, sizeof(storage));

    co::Writer writer = stream;
    EXPECT_EQ(writer.writeAll("hello", 5), co::Result::SUCCESS);
    EXPECT_EQ(stream.writerIndex(), 5u);

    co::Reader reader = stream;
    char output[5]{};
    co::usize count = 0;
    EXPECT_EQ(reader.read(output, 5, &count), co::Result::SUCCESS);
    EXPECT_EQ(count, 5u);
    EXPECT_EQ(std::string(output, 5), "hello");
    EXPECT_EQ(stream.readerIndex(), 5u);

    EXPECT_EQ(reader.read(output, 5, &count), co::Result::END_OF_STREAM);
    EXPECT_EQ(count, 0u);
}

TEST(StreamTest, BufferStreamRejectsWritesPastTheEnd) {
    co::u8 storage[4]{};
    co::BufferStream stream(storage, sizeof(storage));
    co::Writer writer = stream;

    EXPECT_EQ(writer.writeAll("abcdef", 6), co::Result::OUT_OF_MEMORY);
    EXPECT_EQ(stream.writerIndex(), 0u);
}

TEST(StreamTest, BufferStreamIndicesCanBeReset) {
    co::u8 storage[8]{};
    co::BufferStream stream(storage, sizeof(storage));
    co::Writer writer = stream;
    co::Reader reader = stream;

    EXPECT_EQ(writer.writeAll("abc", 3), co::Result::SUCCESS);

    char output[3]{};
    EXPECT_EQ(reader.readAll(output, 3), co::Result::SUCCESS);
    EXPECT_EQ(stream.writerIndex(), 3u);
    EXPECT_EQ(stream.readerIndex(), 3u);

    stream.resetWriterIndex();
    stream.resetReaderIndex();
    EXPECT_EQ(stream.writerIndex(), 0u);
    EXPECT_EQ(stream.readerIndex(), 0u);

    EXPECT_EQ(writer.writeAll("xy", 2), co::Result::SUCCESS);
    EXPECT_EQ(stream.writerIndex(), 2u);
}

TEST(StreamTest, WriterWriteAllHandlesPartialWrites) {
    PartialWriter partial{ 2 };
    co::Writer writer = partial.writer();

    EXPECT_EQ(writer.writeAll("abcdef", 6), co::Result::SUCCESS);
    EXPECT_EQ(partial.calls, 3u);
}

TEST(StreamTest, WriterWriteAllPropagatesErrors) {
    FailingWriter failing;
    co::Writer writer = failing.writer();

    EXPECT_EQ(writer.writeAll("abc", 3), co::Result::IO_ERROR);
}

TEST(StreamTest, WriterWriteCharWritesOneByte) {
    co_test::StringWriter capture;
    co::Writer writer = capture.writer();

    EXPECT_EQ(writer.writeChar('Q'), co::Result::SUCCESS);
    EXPECT_EQ(capture.output, "Q");
}

TEST(StreamTest, ReaderReadAllHandlesPartialReads) {
    FakeReader source{ "abcdef" };
    source.maxChunk = 2;
    co::Reader reader = source.reader();

    char output[6]{};
    EXPECT_EQ(reader.readAll(output, 6), co::Result::SUCCESS);
    EXPECT_EQ(std::string(output, 6), "abcdef");
    EXPECT_EQ(source.position, 6u);
}

TEST(StreamTest, ReaderReadAllReportsUnexpectedEndOfStream) {
    FakeReader source{ "abc" };
    co::Reader reader = source.reader();

    char output[6]{};
    EXPECT_EQ(reader.readAll(output, 6), co::Result::UNEXPECTED_END_OF_STREAM);
}

TEST(StreamTest, NullStreamDiscardsWritesAndSignalsEof) {
    co::NullStream stream;
    co::Writer writer = stream;
    co::Reader reader = stream;

    EXPECT_EQ(writer.writeAll("data", 4), co::Result::SUCCESS);

    char output[4]{};
    co::usize count = 99;
    EXPECT_EQ(reader.read(output, 4, &count), co::Result::END_OF_STREAM);
    EXPECT_EQ(count, 0u);
    EXPECT_EQ(reader.readAll(output, 4), co::Result::UNEXPECTED_END_OF_STREAM);
}

TEST(StreamTest, BufferedWriterFlushesAcrossBufferBoundaries) {
    co::u8 sinkStorage[32]{};
    co::BufferStream sink(sinkStorage, sizeof(sinkStorage));
    co::u8 buffer[4]{};
    co::BufferedWriter buffered(sink, buffer, sizeof(buffer));
    co::Writer writer = buffered;

    EXPECT_EQ(writer.writeAll("abcdefgh", 8), co::Result::SUCCESS);
    EXPECT_EQ(buffered.flush(), co::Result::SUCCESS);
    EXPECT_EQ(std::string(reinterpret_cast<char*>(sinkStorage), 8), "abcdefgh");
}

TEST(StreamTest, BufferedWriterReportsBytesWrittenAndFlushesOnDestruction) {
    co::u8 sinkStorage[8]{};
    co::BufferStream sink(sinkStorage, sizeof(sinkStorage));

    {
        co::u8 buffer[8]{};
        co::BufferedWriter buffered(sink, buffer, sizeof(buffer));
        co::usize written = 0;

        EXPECT_EQ(buffered.write("hello", 5, &written), co::Result::SUCCESS);
        EXPECT_EQ(written, 5u);
    }

    EXPECT_EQ(std::string(reinterpret_cast<char*>(sinkStorage), 5), "hello");
}

TEST(StreamTest, BufferedReaderServesBufferedBytesThenRefills) {
    FakeReader source{ "abcdefghij" };
    co::u8 buffer[4]{};
    co::BufferedReader buffered(source.reader(), buffer, sizeof(buffer));
    co::Reader reader = buffered;

    char output[10]{};
    co::usize count = 0;

    EXPECT_EQ(reader.read(output, 2, &count), co::Result::SUCCESS);
    EXPECT_EQ(count, 2u);

    EXPECT_EQ(reader.read(output + 2, 6, &count), co::Result::SUCCESS);
    EXPECT_EQ(count, 6u);
    EXPECT_EQ(std::string(output, 8), "abcdefgh");
}

TEST(StreamTest, BufferedReaderBypassesBufferForLargeReads) {
    FakeReader source{ "abcdefghij" };
    co::u8 buffer[4]{};
    co::BufferedReader buffered(source.reader(), buffer, sizeof(buffer));
    co::Reader reader = buffered;

    char output[10]{};
    co::usize count = 0;

    EXPECT_EQ(reader.read(output, 2, &count), co::Result::SUCCESS);
    EXPECT_EQ(reader.read(output + 2, 8, &count), co::Result::SUCCESS);
    EXPECT_EQ(count, 8u);
    EXPECT_EQ(std::string(output, 10), "abcdefghij");
}

TEST(StreamTest, BufferedReaderReturnsSuccessWhenEofSuppliesExactlyRequestedBytes) {
    EosWithDataReader source{ "abc" };
    co::u8 buffer[8]{};
    co::BufferedReader buffered(source.reader(), buffer, sizeof(buffer));
    co::Reader reader = buffered;

    char output[3]{};
    co::usize count = 0;

    EXPECT_FALSE(reader.read(output, 3, &count).error());
    EXPECT_EQ(count, 3u);
    EXPECT_EQ(std::string(output, 3), "abc");
}

TEST(StreamTest, WriteIntegerValues) {
    EXPECT_EQ(writeIntText(0), "0");
    EXPECT_EQ(writeIntText(12345), "12345");
    EXPECT_EQ(writeIntText(-42), "-42");
    EXPECT_EQ(writeIntText(std::numeric_limits<co::i64>::max()), "9223372036854775807");
}

TEST(StreamTest, WriteUnsignedIntegerValues) {
    EXPECT_EQ(writeUintText(0), "0");
    EXPECT_EQ(writeUintText(42), "42");
    EXPECT_EQ(writeUintText(std::numeric_limits<co::u64>::max()), "18446744073709551615");
}

TEST(StreamTest, WriteFloatValues) {
    EXPECT_EQ(writeFloatText(0.0), "0.0");
    EXPECT_EQ(writeFloatText(1.0), "1.0");
    EXPECT_EQ(writeFloatText(-2.5), "-2.5");
    EXPECT_EQ(writeFloatText(1.25), "1.25");
    EXPECT_EQ(writeFloatText(3.14159, 3), "3.141");
    EXPECT_EQ(writeFloatText(std::numeric_limits<co::f64>::quiet_NaN()), "NaN");
    EXPECT_EQ(writeFloatText(std::numeric_limits<co::f64>::infinity()), "Infinity");
    EXPECT_EQ(writeFloatText(-std::numeric_limits<co::f64>::infinity()), "-Infinity");
}

TEST(StreamTest, WriteHexValues) {
    EXPECT_EQ(writeHexText(0xABCDEF), "ABCDEF");
    EXPECT_EQ(writeHexText(0xABCDEF, 0, true), "abcdef");
    EXPECT_EQ(writeHexText(0x1F, 4), "001F");
    EXPECT_EQ(writeHexText(0, 4), "0000");

    EXPECT_EQ(writeHexText(0), "0");
}

TEST(StreamTest, WriteHexRejectsTooManyMinimumDigits) {
    co_test::StringWriter capture;

    EXPECT_EQ(co::writeHex(1, capture.writer(), 17), co::Result::INVALID_ARGUMENT);
    EXPECT_TRUE(capture.output.empty());
}

TEST(StreamTest, WriteHexEncoder) {
    const co::u8 bytes[] = { 0x01, 0xAB, 0xFF };

    EXPECT_EQ(render([&](co::Writer writer) {
        return co::write(co::HexEncoder{ { bytes, 3 }, true }, writer);
    }), "01ABFF");

    EXPECT_EQ(render([&](co::Writer writer) {
        return co::write(co::HexEncoder{ { bytes, 3 }, false }, writer);
    }), "01abff");
}

TEST(StreamTest, WriteFloatLimiter) {
    EXPECT_EQ(render([](co::Writer writer) {
        return co::write(co::FloatLimiter(3.14159, 3), writer);
    }), "3.141");
}

TEST(StreamTest, WritePrimitiveOverloads) {
    EXPECT_EQ(writeValue(true), "true");
    EXPECT_EQ(writeValue(false), "false");

    EXPECT_EQ(writeValue('A'), "A");
    EXPECT_EQ(writeValue(co::i32(-7)), "-7");
    EXPECT_EQ(writeValue(co::u32(7)), "7");
    EXPECT_EQ(writeValue(co::f64(1.5)), "1.5");
    EXPECT_EQ(writeValue(co::f32(1.5f)), "1.5");
    EXPECT_EQ(writeValue(co::Result(co::Result::INVALID_ARGUMENT)), "-1");
    EXPECT_EQ(writeValue(co::StringView("hello")), "hello");
    EXPECT_EQ(writeValue("hello"), "hello");
}

TEST(StreamTest, WritePointerPrintsHexAddress) {
    int value = 0;
    const std::string result = writeValue(&value);

    EXPECT_EQ(result.substr(0, 2), "0x");
    EXPECT_EQ(result.length(), 2u + 2u * sizeof(int*));
}
