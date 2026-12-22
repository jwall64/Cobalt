#include <Cobalt/Core/Stream.hpp>
#include <Cobalt/Core/Result.hpp>
#include <Cobalt/Core/Math.hpp>
#include <Cobalt/Platform/Logging.hpp>

#include <cstring>
#include <cmath>

co::Result co::BufferStream::_write(void* impl, const void* data, usize length, usize* bytesWritten) noexcept {

    co::BufferStream* writer = static_cast<co::BufferStream*>(impl);

    if(writer->_mWriterIndex + length > writer->_mBuffer.length()) {
        return co::Result::OUT_OF_MEMORY;
    }
    memcpy(writer->_mBuffer.data() + writer->_mWriterIndex, data, length);
    writer->_mWriterIndex += length;
    if(bytesWritten) {
        *bytesWritten = length;
    }
    return Result::SUCCESS;
}

co::Result co::BufferStream::_read(void* impl, void* data, usize length, usize* bytesRead) noexcept {

    co::BufferStream* reader = static_cast<co::BufferStream*>(impl);

    if(reader->_mReaderIndex >= reader->_mWriterIndex) {
        if(bytesRead) *bytesRead = 0;
        return co::Result::END_OF_STREAM;
    }

    usize remaining = reader->_mWriterIndex - reader->_mReaderIndex;
    usize toRead = min(length, remaining);
    memcpy(data, reader->_mBuffer.data() + reader->_mReaderIndex, toRead);
    reader->_mReaderIndex += toRead;
    if(bytesRead) {
        *bytesRead = toRead;
    }
    return Result::SUCCESS;
}

co::Result co::BufferedWriter::flush() noexcept {
    CO_CHECK(_mSink.writeAll(_pBuffer, _mPos));
    _mPos = 0;
    return co::Result::SUCCESS;
}

co::Result co::BufferedWriter::write(const void* data, usize length, usize* bytesWritten) noexcept {

    if(_mBufLen == 0) return _mSink.write(data, length, bytesWritten);

    usize bufRemaining = _mBufLen - _mPos;
    usize index = 0;
    const u8* bytes = static_cast<const u8*>(data);

    while(length > bufRemaining) {
        memcpy(_pBuffer + _mPos, bytes + index, bufRemaining);
        _mPos += bufRemaining;
        length -= bufRemaining;
        index += bufRemaining;

        CO_CHECK(flush());
        bufRemaining = _mBufLen;
    }

    if(length > 0) {
        memcpy(_pBuffer + _mPos, bytes + index, length);
        index += length;
        _mPos += length;
    }

    if(bytesWritten) *bytesWritten = index;
    return co::Result::SUCCESS;

}

co::Result co::BufferedReader::read(void* data, usize length, usize* bytesRead) noexcept {

    usize remaining = _mAvailable - _mPos;
    usize index = 0;
    u8* bytes = static_cast<u8*>(data);

    if(length <= remaining) {
        memcpy(bytes, _pBuffer + _mPos, length);
        _mPos += length;

        if(bytesRead) *bytesRead = length;
        return co::Result::SUCCESS;
    }

    if(remaining > 0) {
        memcpy(bytes, _pBuffer + _mPos, remaining);
        length -= remaining;
        index += remaining;
    }

    _mAvailable = 0;
    _mPos = 0; 

    if(length > _mBufLen) {
        
        usize justRead = 0;
        co::Result out = _mSource.read(static_cast<u8*>(data) + remaining, length, &justRead);
        if(out.error()) return out;

        index += justRead;
        if(bytesRead) *bytesRead = index;

        return out;
    }

    co::Result res = _mSource.read(_pBuffer, _mBufLen, &_mAvailable);
    if(res.error()) return res;

    usize toCopy = co::min(_mAvailable, length);
    memcpy(bytes + index, _pBuffer, toCopy);

    _mPos += toCopy;
    index += toCopy;
    
    if(bytesRead) *bytesRead = index;

    if(res == co::Result::END_OF_STREAM && _mAvailable > length) return co::Result::SUCCESS;
    return res;
}



co::Result co::Writer::writeString(StringView str) noexcept {
    return writeAll(str.data(), str.length());
}

co::Result co::writeInt(i64 value, Writer writer) noexcept {

    if(value < 0) {
        CO_CHECK(writer.writeChar('-'));
        if(value == INT64_MIN) {
            value = INT64_MAX;
        } else {
            value = -value;
        }
    }

    return writeUint(static_cast<u64>(value), writer);
}

co::Result co::writeUint(u64 value, Writer writer) noexcept {

    if(value == 0) {
        return writer.writeChar('0');
    }

    u8 buffer[20];
    u8 index = 20;

    while(value > 0) {
        u8 lastDigit = value % 10;
        buffer[--index] = '0' + lastDigit;
        value /= 10;
    }

    return writer.writeAll(buffer + index, 20 - index);
}

co::Result co::writeFloat(f64 value, Writer writer, u8 precision) noexcept {

    static constexpr StringView nan("NaN");
    static constexpr StringView inf("Infinity");

    if(value < 0) {
        char c = '-';
        CO_CHECK(writer.writeAll(&c, 1));
        value = -value;
    }

    i32 fpInfo = std::fpclassify(value);
    if(fpInfo == FP_INFINITE) {
        return writer.writeString(inf);
    } else if(fpInfo == FP_NAN) {
        return writer.writeString(nan);
    }

    u64 wholePart = static_cast<u64>(value);
    f64 fractionalPart = value - static_cast<f64>(wholePart);

    CO_CHECK(writeUint(wholePart, writer));
    CO_CHECK(writer.writeChar('.'));

    if(fractionalPart == 0) {
        return writer.writeChar('0');
    }

    precision = co::min(precision, static_cast<u8>(15));

    u8 buffer[15];
    u8 digit = 0;
    u8 index = 0;
    u8 lastNonZeroIndex = 0;

    while(fractionalPart > 0 && index < precision) {
        fractionalPart *= 10;
        digit = static_cast<u8>(fractionalPart);

        buffer[index++] = '0' + digit;
        if(digit != 0) {
            lastNonZeroIndex = index;
        }

        fractionalPart -= digit;
    }

    if(lastNonZeroIndex == 0) {
        return writer.writeChar('0');
    } else {
        return writer.writeAll(buffer, lastNonZeroIndex);
    }
}

co::Result co::writeHex(u64 value, Writer writer, u8 minDigits, bool lower) noexcept {
 
    if(minDigits > 16) return co::Result::INVALID_ARGUMENT;

    if(value == 0 && minDigits == 0) {
        return writer.writeChar('0');
    }

    u8 buffer[16]{};
    u8 index = 16;

    char letterOffset = lower ? 'a' : 'A';

    while(value > 0) {
        u8 lastDigit = value & 0xF;
        if(lastDigit > 9) {
            buffer[--index] = letterOffset + (lastDigit - 10);
        } else {
            buffer[--index] = '0' + lastDigit;
        }
        value >>= 4;
    }
    while((16 - index) < minDigits) {
        buffer[--index] = '0';
    }

    return writer.writeAll(buffer + index, 16 - index);

}


co::Result co::write(HexEncoder encoder, Writer writer) noexcept {

    char numberOffset = '0';
    char letterOffset = (encoder.upper ? 'A' : 'a') - 10;
    for(u8 byte : encoder.data) {

        u8 n1 = (byte >> 4) & 0xF;
        u8 n2 = byte & 0xF;

        char hex[2] = {
            static_cast<char>(n1 + (n1 < 10) * numberOffset + (n1 >= 10) * letterOffset),
            static_cast<char>(n2 + (n2 < 10) * numberOffset + (n2 >= 10) * letterOffset)
        };
        CO_CHECK(writer.writeAll(hex, 2));
    }
    return co::Result::SUCCESS;
}
