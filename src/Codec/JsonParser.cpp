#include <Cobalt/Codec/Json.hpp>

#include <Cobalt/Core/Span.hpp>
#include <Cobalt/Core/Result.hpp>
#include <Cobalt/Core/Stream.hpp>
#include <Cobalt/Core/Math.hpp>
#include <Cobalt/Platform/Logging.hpp>
#include <Cobalt/Platform/Allocator.hpp>
#include <Cobalt/Codec/Utf8.hpp>

namespace {

struct _ParseContext {
    co::Reader reader;
    co::LinearAllocator storage;
    co::Optional<co::LinearAllocator> tempStorage;
    co::JsonElement outElement;
    usize bufferIndex;
    usize bufferLength;
    usize bufferCapacity;
    char* buffer;
    bool retainOrder;

    char lastRead() { 
        return buffer[bufferIndex];
    }

    co::Result nextChar() {
        if(bufferIndex + 1 >= bufferLength) [[unlikely]] {
            if(reader.pfnRead == nullptr) return co::Result::UNEXPECTED_END_OF_STREAM;
            usize bytesRead = 0;
            while(bytesRead == 0) {
                co::Result res = reader.read(buffer, bufferCapacity, &bytesRead);
                if(res.error()) return res;
                if(res == co::Result::END_OF_STREAM && bytesRead == 0) {
                    return co::Result::UNEXPECTED_END_OF_STREAM;
                }
            }
            bufferLength = bytesRead;
            bufferIndex = 0;
        } else {
            bufferIndex++;
        }
        return co::Result::SUCCESS;
    }

    co::Result nextChars(usize count, const char** read) {
        if(count > bufferCapacity) [[unlikely]] {
            return co::Result::UNEXPECTED_END_OF_STREAM;
        }
        if(bufferIndex + count >= bufferLength) [[unlikely]] {
            if(reader.pfnRead == nullptr) return co::Result::UNEXPECTED_END_OF_STREAM;

            usize toSave = bufferLength - bufferIndex - 1;
            if(toSave > 0) {
                memmove(buffer, buffer + bufferIndex + 1, toSave);
            }
            bufferLength = toSave;

            usize bytesRead = 0;
            while(bufferLength < count) {
                co::Result res = reader.read(buffer + bufferLength, bufferCapacity - bufferLength, &bytesRead);
                if(res.error()) return res;
                bufferLength += bytesRead;

                if(res == co::Result::END_OF_STREAM && bufferLength < count) {
                    return co::Result::UNEXPECTED_END_OF_STREAM;
                }
            }

            *read = buffer;
            bufferIndex = count - 1;
        } else {
            *read = buffer + bufferIndex + 1;
            bufferIndex += count;
        }

        return co::Result::SUCCESS;
    }

};

i32 _hexDigit(char c) {
    if(c >= '0' && c <= '9') return c - '0';
    if(c >= 'a' && c <= 'f') return c - 'a' + 10;
    if(c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

bool _isWhitespace(char c) {
    return c == ' ' || c == '\n' || c == '\r' || c == '\t';
}

co::Result _nextToken(_ParseContext* context) {
    do {
        co::Result res = context->nextChar();
        if(res.error()) return res;
    } while(_isWhitespace(context->lastRead()));
    return co::Result::SUCCESS;
}

co::Result _readString(_ParseContext* context, co::LinearAllocator storage, co::StringView* out) {

    if(context->lastRead() != '"') {
        return co::Result::UNEXPECTED_TOKEN;
    }
    char* begin = static_cast<char*>(storage.end());

    while(true) {
        if(context->lastRead() < 0x20 && context->lastRead() >= 0) {
            CO_DEBUG("Found invalid character ", static_cast<u8>(context->lastRead()), " while attempting to parse a JSON string");
            return co::Result::PARSE_ERROR;
        }

        CO_CHECK(context->nextChar());
        char c = context->lastRead();

        if(c == '\\') {
            CO_CHECK(context->nextChar());
            char next = context->lastRead();

            switch(next) {
                case '"': {
                    CO_CHECK(storage.write("\"", 1));
                    break;
                }
                case '\\': {
                    CO_CHECK(storage.write("\\", 1));
                    break;
                }
                case '/': {
                    CO_CHECK(storage.write("/", 1));
                    break;
                }
                case 'b': {
                    CO_CHECK(storage.write("\b", 1));
                    break;
                }
                case 'f': {
                    CO_CHECK(storage.write("\f", 1));
                    break;
                }
                case 'n': {
                    CO_CHECK(storage.write("\n", 1));
                    break;
                }
                case 'r': {
                    CO_CHECK(storage.write("\r", 1));
                    break;
                }
                case 't': {
                    CO_CHECK(storage.write("\t", 1));
                    break;
                }
                case 'u': {
                    const char* codePointHex;
                    CO_CHECK(context->nextChars(4, &codePointHex));

                    u32 codePoint = 0;
                    for(auto i = 0 ; i < 4 ; i++) {
                        i32 val = _hexDigit(codePointHex[i]);
                        if(val == -1) return co::Result::PARSE_ERROR;
                        codePoint |= (val & 0xF) << ((3 - i) * 4);
                    }

                    // Surrogate pair
                    if(codePoint >= 0xD800 && codePoint <= 0xDBFF) {

                        const char* lowHalf;
                        CO_CHECK(context->nextChars(6, &lowHalf));

                        if(lowHalf[0] != '\\') return co::Result::PARSE_ERROR;
                        if(lowHalf[1] != 'u') return co::Result::PARSE_ERROR;

                        const char* lowHex = lowHalf + 2;
                        i32 lowSurrogate = 0;
                        for(auto i = 0 ; i < 4 ; i++) {
                            i32 val = _hexDigit(lowHex[i]);
                            if(val == -1) return co::Result::PARSE_ERROR;
                            lowSurrogate |= (val & 0xF) << ((3 - i) * 4);
                        }

                        if(lowSurrogate < 0xDC00 || lowSurrogate > 0xDFFF) {
                            return co::Result::PARSE_ERROR;
                        }

                        codePoint = 0x10000 + ((codePoint - 0xD800) << 10) + (lowSurrogate - 0xDC00);
                    }

                    char unicode[4]{};
                    co::BufferStream buf(unicode, 4);
                    CO_CHECK(co::writeCodePoint(buf, codePoint));

                    storage.write(unicode, buf.writerIndex());
                    break;
                }
                default: {
                    CO_DEBUG("Found invalid escape sequence \\", context->lastRead(), " while attempting to parse a JSON string");
                    return co::Result::PARSE_ERROR;
                }
            }
        }
        else if(c == '\"') {
            break;
        } 
        else {
            storage.write(&c, 1);
        }
    }

    char nt = 0;
    storage.write(&nt, 1);

    char* last = static_cast<char*>(storage.end());
    usize length = last - begin;

    usize alignedLength = co::alignUp(length, sizeof(void*));
    usize padding = alignedLength - length;

    if(padding > 0) {
        void* paddingData = nullptr;
        CO_CHECK(storage.push(&paddingData, padding));
        memset(paddingData, 0, padding);
    }

    *out = co::StringView(begin, length - 1, true);
    return co::Result::SUCCESS;
}

co::Result _parseString(_ParseContext* context) {
    co::StringView sv{};
    CO_CHECK(_readString(context, context->storage, &sv));

    co::Result res = _nextToken(context);
    if(res.error() && res != co::Result::UNEXPECTED_END_OF_STREAM) return res;

    context->outElement = sv;

    return co::Result::SUCCESS;
}

co::Result _parseElement(_ParseContext* context);

co::Result _parseArrayInPlace(_ParseContext* context, usize depth = 0) {

    co::JsonElement elements[128] = {};
    usize startIndex = 0;
    usize elementCount = 0;
    bool done = false;
    while(true) {

        CO_CHECK(_parseElement(context));

        elements[elementCount++] = context->outElement;

        if(context->lastRead() == ']') {

            co::Result res = _nextToken(context);
            if(res.error() && res != co::Result::UNEXPECTED_END_OF_STREAM) return res;

            done = true;
            break;
        }
        if(context->lastRead() != ',') {
            CO_DEBUG("Found invalid character ", context->lastRead(), " after parsing an array element (in place)");
            return co::Result::UNEXPECTED_TOKEN;
        }

        CO_CHECK(_nextToken(context));
        if(elementCount >= 128) break;
    }

    if(done) {

        usize totalElements = elementCount + (depth * 128);

        void* outElements;
        CO_CHECK(context->storage.push(&outElements, totalElements * sizeof(co::JsonElement)));

        co::JsonArray array = {
            .elements = static_cast<co::JsonElement*>(outElements),
            .count = totalElements
        };

        context->outElement = array;
        
    } else {
        CO_CHECK(_parseArrayInPlace(context, depth + 1));
    }

    memcpy(context->outElement.asArray().elements + (depth * 128), elements, elementCount * sizeof(co::JsonElement));
    return co::Result::SUCCESS;
}

co::Result _parseArray(_ParseContext* context) {

    if(context->lastRead() != '[') {
        CO_DEBUG("Found invalid character ", context->lastRead(), " while trying to parse an array");
        return co::Result::UNEXPECTED_TOKEN;
    }

    CO_CHECK(_nextToken(context));
    if(context->lastRead() == ']') {

        co::Result res = _nextToken(context);
        if(res.error() && res != co::Result::UNEXPECTED_END_OF_STREAM) return res;

        context->outElement = co::JsonArray {
            .elements = nullptr,
            .count = 0
        };

        return co::Result::SUCCESS;
    }

    if(!context->tempStorage.hasValue()) return _parseArrayInPlace(context);

    void* firstElement = context->tempStorage->end();
    usize elements = 0;
    while(true) {

        CO_CHECK(_parseElement(context));
        CO_CHECK(context->tempStorage->write(&context->outElement, sizeof(co::JsonElement)));

        elements++;

        if(context->lastRead() == ']') {

            co::Result res = _nextToken(context);
            if(res.error() && res != co::Result::UNEXPECTED_END_OF_STREAM) return res;

            void* outElements = nullptr;
            res = context->storage.push(&outElements, elements * sizeof(co::JsonElement));
            if(res.error()) return res;

            memcpy(outElements, firstElement, elements * sizeof(co::JsonElement));

            context->outElement = co::JsonArray {
                .elements = static_cast<co::JsonElement*>(outElements),
                .count = elements
            };

            return co::Result::SUCCESS;
        }
        if(context->lastRead() != ',') {
            CO_DEBUG("Found invalid character ", context->lastRead(), " after parsing an array element");
            return co::Result::UNEXPECTED_TOKEN;
        }
        CO_CHECK(_nextToken(context));
    }
}


void _fillBuckets(co::ConstSpan<co::JsonObject::Entry> unorderedEntries, co::JsonObject* obj) {

    CO_ASSERT(unorderedEntries.length() == obj->entryCount);

    const co::JsonObject::Entry* source = unorderedEntries.data();
    if(source == obj->entries) {
        source = obj->entries + obj->entryCount;
        memcpy(obj->entries + obj->entryCount, obj->entries, sizeof(co::JsonObject::Entry) * obj->entryCount);
    }

    for(usize i = 0 ; i < obj->entryCount ; i++) {
        usize bucket = source[i].key.hash() % obj->bucketCount;
        obj->buckets[bucket].count++;
    }

    usize currentOffset = 0;
    for(usize i = 0 ; i < obj->bucketCount ; i++) {
        obj->buckets[i].offset = currentOffset;
        currentOffset += obj->buckets[i].count;
    }

    for(usize i = 0 ; i < obj->entryCount ; i++) {
        usize bucket = source[i].key.hash() % obj->bucketCount;
        obj->entries[obj->buckets[bucket].offset++] = source[i];
    }

    for(usize i = 0 ; i < obj->bucketCount ; i++) {
        obj->buckets[i].offset -= obj->buckets[i].count;
    }
}


co::Result _parseObjectInPlace(_ParseContext* context, usize depth = 0) {

    co::JsonObject::Entry entries[128] = {};
    usize entryCount = 0;
    bool done = false;
    while(true) {

        co::JsonObject::Entry nextEntry = {};
        
        CO_CHECK(_parseString(context));
        if(context->lastRead() != ':') {
            CO_DEBUG("Found invalid character ", context->lastRead(), " after parsing an object key (in place)");
            return co::Result::UNEXPECTED_TOKEN;
        }

        nextEntry.key = context->outElement.asString();

        CO_CHECK(_nextToken(context));
        CO_CHECK(_parseElement(context));

        nextEntry.value = context->outElement;
        entries[entryCount++] = nextEntry;

        if(context->lastRead() == '}') {

            co::Result res = _nextToken(context);
            if(res.error() && res != co::Result::UNEXPECTED_END_OF_STREAM) return res;

            done = true;
            break;
        }
        if(context->lastRead() != ',') {
            CO_DEBUG("Found invalid character ", context->lastRead(), " after parsing an object value (in place) bufferIndex: ", context->bufferIndex);
            return co::Result::UNEXPECTED_TOKEN;
        }

        CO_CHECK(_nextToken(context));
        if(entryCount >= 128) break;
    }


    if(done) {

        usize totalEntries = entryCount + (depth * 128);
        usize bucketCount = context->retainOrder || (totalEntries == 1) ? 1 : totalEntries * 2;
        usize startIndex = context->storage.index();

        co::JsonObject::Bucket* outBuckets;
        CO_CHECK(context->storage.allocate(&outBuckets, bucketCount));

        co::JsonObject::Entry* outElements;
        co::Result res = context->storage.allocate(&outElements, totalEntries * 2);
        if(res.error()) {
            CO_CHECK(context->storage.popTo(startIndex));
            return res;
        }

        co::JsonObject obj = {
            .entries = outElements,
            .entryCount = totalEntries,
            .buckets = outBuckets,
            .bucketCount = bucketCount
        };
        context->outElement = obj;


    } else {
        CO_CHECK(_parseObjectInPlace(context, depth + 1));
    }

    memcpy(context->outElement.asObject().entries + (depth * 128), entries, entryCount * sizeof(co::JsonObject::Entry));

    if(depth == 0) {
        co::JsonObject obj = context->outElement.asObject();
        _fillBuckets(co::ConstSpan(obj.entries, obj.entryCount), &obj);
        CO_CHECK(context->storage.pop(obj.entryCount * sizeof(co::JsonObject::Entry)));
        context->outElement = obj;
    }

    return co::Result::SUCCESS;
}

co::Result _parseObject(_ParseContext* context) {

    if(context->lastRead() != '{') return co::Result::UNEXPECTED_TOKEN;

    CO_CHECK(_nextToken(context));
    if(context->lastRead() == '}') {

        co::Result res = _nextToken(context);
        if(res.error() && res != co::Result::UNEXPECTED_END_OF_STREAM) return res;

        context->outElement = co::JsonObject {
            .entries = nullptr,
            .entryCount = 0,
            .buckets = nullptr,
            .bucketCount = 0
        };
        return co::Result::SUCCESS;
    }

    if(!context->tempStorage.hasValue()) return _parseObjectInPlace(context);

    co::JsonObject::Entry* firstEntry = static_cast<co::JsonObject::Entry*>(context->tempStorage->end());
    usize entries = 0;

    co::JsonObject::Entry* outElements = nullptr;
    co::JsonObject::Bucket* outBuckets = nullptr;

    while(true) {

        co::JsonObject::Entry nextEntry = {};
        
        CO_CHECK(_parseString(context));

        if(context->lastRead() != ':') {
            CO_DEBUG("Found invalid character ", context->lastRead(), " after parsing an object key");
            return co::Result::UNEXPECTED_TOKEN;
        }

        nextEntry.key = context->outElement.asString();

        CO_CHECK(_nextToken(context));
        CO_CHECK(_parseElement(context));

        nextEntry.value = context->outElement;

        CO_CHECK(context->tempStorage->write(&nextEntry, sizeof(co::JsonObject::Entry)));

        entries++;

        if(context->lastRead() == '}') {

            co::Result res = _nextToken(context);
            if(res.error() && res != co::Result::UNEXPECTED_END_OF_STREAM) return res;

            usize bucketCount = context->retainOrder ? 1 : entries * 2;

            CO_CHECK(context->storage.allocate(&outElements, entries));
            CO_CHECK(context->storage.allocate(&outBuckets, bucketCount));

            co::JsonObject obj = co::JsonObject {
                .entries = outElements,
                .entryCount = entries,
                .buckets = outBuckets,
                .bucketCount = bucketCount
            };
            _fillBuckets(co::ConstSpan<co::JsonObject::Entry>(firstEntry, entries), &obj);
            context->outElement = obj;

            return co::Result::SUCCESS;
        }
        if(context->lastRead() != ',') {
            CO_DEBUG("Found invalid character ", context->lastRead(), " after parsing an object value");
            return co::Result::UNEXPECTED_TOKEN;
        }
        CO_CHECK(_nextToken(context));
    }
}


co::Result _parseExponentPart(_ParseContext* context, u64 wholePart, f64 decimalPart, bool negative) {

    bool expNegative = false;
    CO_CHECK(context->nextChar());
    if(context->lastRead() == '-') {
        expNegative = true;
        CO_CHECK(context->nextChar());
    } else if(context->lastRead() == '+') {
        CO_CHECK(context->nextChar());
    }

    if(context->lastRead() < '0' || context->lastRead() > '9') {
        return co::Result::PARSE_ERROR;
    }

    u64 exponent = 0;
    while(true) {
        if(context->lastRead() >= '0' && context->lastRead() <= '9') {
            exponent *= 10;
            exponent += context->lastRead() - '0';

            co::Result res = context->nextChar();
            if(res.error()) {
                if(res != co::Result::UNEXPECTED_END_OF_STREAM) return res;
                break;
            }
            continue;
        }
        else if(_isWhitespace(context->lastRead())) {
            co::Result res = _nextToken(context);
            if(res.error() && res != co::Result::UNEXPECTED_END_OF_STREAM) return res;
            break;
        }
        else {
            break;
        }
    }


    if(decimalPart != 0.0) {
        f64 finalValue = static_cast<f64>(wholePart) + decimalPart;
        if(negative) finalValue = -finalValue;

        if(expNegative) {
            for(usize i = 0 ; i < exponent ; i++) {
                finalValue /= 10.0;
            }
        } else {
            for(usize i = 0 ; i < exponent ; i++) {
                finalValue *= 10.0;
            }
        }

        context->outElement = co::JsonNumber {
            .type = co::JsonNumberType::FLOAT,
            .floatValue = finalValue
        };
    } else {
        if(expNegative) {
            f64 finalValue = static_cast<f64>(wholePart);
            for(usize i = 0 ; i < exponent ; i++) {
                finalValue /= 10.0;
            }
            if(negative) finalValue = -finalValue;
            context->outElement = co::JsonNumber {
                .type = co::JsonNumberType::FLOAT,
                .floatValue = finalValue
            };
        } else {
            for(usize i = 0 ; i < exponent ; i++) {
                wholePart *= 10;
            }

            if(negative) {
                context->outElement = co::JsonNumber {
                    .type = co::JsonNumberType::SIGNED,
                    .intValue = -static_cast<i64>(wholePart)
                };
            } else {
                context->outElement = co::JsonNumber {
                    .type = co::JsonNumberType::UNSIGNED,
                    .uintValue = wholePart
                };
            }
        }
    }

    return co::Result::SUCCESS;
}

co::Result _parseDecimalPart(_ParseContext* context, u64 wholePart, bool negative) {

    CO_CHECK(context->nextChar());
    if(context->lastRead() < '0' || context->lastRead() > '9') {
        return co::Result::PARSE_ERROR;
    }

    usize digits = 1;
    u64 decimalPart = context->lastRead() - '0';
    
    while(true) {
        co::Result res = context->nextChar();
        if(res.error()) {
            if(res != co::Result::UNEXPECTED_END_OF_STREAM) return res;
        } else {
            if(context->lastRead() == 'e' || context->lastRead() == 'E') {
                f64 frac = static_cast<f64>(decimalPart);
                for(usize i = 0 ; i < digits ; i++) {
                    frac /= 10.0;
                }
                return _parseExponentPart(context, wholePart, frac, negative);
            }
            else if(context->lastRead() >= '0' && context->lastRead() <= '9') {
                decimalPart *= 10;
                decimalPart += context->lastRead() - '0';
                digits++;
                continue;
            }
            else if(_isWhitespace(context->lastRead())) {
                res = _nextToken(context);
                if(res.error() && res != co::Result::UNEXPECTED_END_OF_STREAM) return res;
            }
        }

        f64 after = static_cast<f64>(decimalPart);
        for(auto i = 0 ; i < digits ; i++) {
            after /= 10.0;
        }
        f64 finalValue = static_cast<f64>(wholePart) + after;
        if(negative) finalValue = -finalValue;
        context->outElement = co::JsonNumber {
            .type = co::JsonNumberType::FLOAT,
            .floatValue = finalValue
        };

        return co::Result::SUCCESS;
    }
}


co::Result _parseNumber(_ParseContext* context) {

    bool negative = false;
    if(context->lastRead() == '-') {
        negative = true;
        CO_CHECK(context->nextChar());
    }

    if(context->lastRead() == '0') {
        // Zero or decimal

        co::Result res = context->nextChar();
        if(res.error()) {
            if(res != co::Result::UNEXPECTED_END_OF_STREAM) return res;
        } else {
            if(context->lastRead() >= '1' && context->lastRead() <= '9') {
                return co::Result::PARSE_ERROR;
            }
            if(context->lastRead() == '.') {
                return _parseDecimalPart(context, 0, negative);
            }
            else if(context->lastRead() == 'e' || context->lastRead() == 'E') {
                return _parseExponentPart(context, 0, 0.0, negative);
            }
            else if(_isWhitespace(context->lastRead())) {
                res = _nextToken(context);
                if(res.error() && res != co::Result::UNEXPECTED_END_OF_STREAM) return res;
            }
        }
        context->outElement = co::JsonNumber {
            .type = co::JsonNumberType::SIGNED,
            .intValue = 0
        };
        return co::Result::SUCCESS;
    }

    if(context->lastRead() < '1' || context->lastRead() > '9') {
        return co::Result::PARSE_ERROR;
    }

    u64 wholePart = context->lastRead() - '0';

    while(true) {
        co::Result res = context->nextChar();

        if(res.error()) {
            if(res != co::Result::UNEXPECTED_END_OF_STREAM) return res;
        } else {
            if(context->lastRead() == '.') {
                return _parseDecimalPart(context, wholePart, negative);
            }
            else if(context->lastRead() == 'e' || context->lastRead() == 'E') {
                return _parseExponentPart(context, wholePart, 0.0, negative);
            }
            else if(context->lastRead() >= '0' && context->lastRead() <= '9') {
                wholePart *= 10;
                wholePart += context->lastRead() - '0';
                continue;
            }
            else if(_isWhitespace(context->lastRead())) {
                res = _nextToken(context);
                if(res.error() && res != co::Result::UNEXPECTED_END_OF_STREAM) return res;
            }
        }


        if(negative) {
            context->outElement = co::JsonNumber {
                .type = co::JsonNumberType::SIGNED, 
                .intValue = -static_cast<i64>(wholePart)
            };
        } else {
            context->outElement = co::JsonNumber {
                .type = co::JsonNumberType::UNSIGNED, 
                .uintValue = wholePart
            };
        }

        return co::Result::SUCCESS;
    }
}

co::Result _parseElement(_ParseContext* context) {

    char c = context->lastRead();
    switch(c) {
        case 'n': { // null
            const char* remaining = nullptr;
            CO_CHECK(context->nextChars(3, &remaining));
            if(memcmp(remaining, "ull", 3) != 0) {
                return co::Result::PARSE_ERROR;
            }
            context->outElement = {};
            co::Result res = _nextToken(context);
            if(res.error() && res != co::Result::UNEXPECTED_END_OF_STREAM) return res;
            return co::Result::SUCCESS;
        }
        case 't': { // true
            const char* remaining = nullptr;
            CO_CHECK(context->nextChars(3, &remaining));
            if(memcmp(remaining, "rue", 3) != 0) {
                return co::Result::PARSE_ERROR;
            }
            context->outElement = true;
            co::Result res = _nextToken(context);
            if(res.error() && res != co::Result::UNEXPECTED_END_OF_STREAM) return res;
            return co::Result::SUCCESS;
        }
        case 'f': { // false
            const char* remaining = nullptr;
            CO_CHECK(context->nextChars(4, &remaining));
            if(memcmp(remaining, "alse", 4) != 0) {
                return co::Result::PARSE_ERROR;
            }
            context->outElement = false;
            co::Result res = _nextToken(context);
            if(res.error() && res != co::Result::UNEXPECTED_END_OF_STREAM) return res;
            return co::Result::SUCCESS;
        }
        case '"': return _parseString(context);
        case '[': return _parseArray(context); 
        case '{': return _parseObject(context);
        default:
            if(c >= '0' && c <= '9' || c == '-') return _parseNumber(context);
            CO_DEBUG("Found invalid character ", c, "while attempting to parse a JSON element");
            return co::Result::UNEXPECTED_TOKEN;
    }
}

}


co::Result co::parseJson(Reader reader, LinearAllocator storage, JsonElement* outElement, Optional<LinearAllocator> tempStorage, bool retainOrder) {

    if(tempStorage.hasValue() && tempStorage->impl() == storage.impl()) return co::Result::INVALID_ARGUMENT;

    char buffer[4096]{};

    _ParseContext ctx = {
        .reader = reader,
        .storage = storage,
        .tempStorage = tempStorage,
        .outElement = {},
        .bufferIndex = 0,
        .bufferLength = 0,
        .bufferCapacity = 4096,
        .buffer = buffer,
        .retainOrder = retainOrder
    };


    co::Result res = reader.read(buffer, 4096, &ctx.bufferLength);
    if(res.error()) return res;
    if(res == co::Result::END_OF_STREAM && ctx.bufferLength == 0) {
        return co::Result::UNEXPECTED_END_OF_STREAM;
    }

    while(_isWhitespace(ctx.lastRead())) {
        CO_CHECK(ctx.nextChar());
    }
    CO_CHECK(_parseElement(&ctx));

    if(outElement) *outElement = ctx.outElement;
    return co::Result::SUCCESS;

}

co::Result co::parseJson(StringView str, LinearAllocator storage, JsonElement* outElement, Optional<LinearAllocator> tempStorage, bool retainOrder) {

    if(tempStorage.hasValue() && tempStorage->impl() == storage.impl()) return co::Result::INVALID_ARGUMENT;
    if(str.empty()) return Result::UNEXPECTED_END_OF_STREAM;

    _ParseContext ctx = {
        .reader = {},
        .storage = storage,
        .tempStorage = tempStorage,
        .outElement = {},
        .bufferIndex = 0,
        .bufferLength = str.length(),
        .bufferCapacity = str.length(),
        .buffer = const_cast<char*>(str.data()),
        .retainOrder = retainOrder
    };

    while(_isWhitespace(ctx.lastRead())) {
        CO_CHECK(ctx.nextChar());
    }
    CO_CHECK(_parseElement(&ctx));

    if(outElement) *outElement = ctx.outElement;
    return co::Result::SUCCESS;

}

co::Result co::parseJsonNumber(Reader reader, JsonNumber* outNumber) {

    char buffer[256]{};

    _ParseContext ctx = {
        .reader = reader,
        .storage = co::LinearAllocator(nullptr, nullptr),
        .tempStorage = {},
        .outElement = {},
        .bufferIndex = 0,
        .bufferLength = 0,
        .bufferCapacity = 256,
        .buffer = buffer
    };

    co::Result res = reader.read(buffer, 256, &ctx.bufferLength);
    if(res.error()) return res;
    if(res == co::Result::END_OF_STREAM && ctx.bufferLength == 0) {
        return co::Result::UNEXPECTED_END_OF_STREAM;
    }

    if(ctx.lastRead() >= '0' && ctx.lastRead() <= '9' || ctx.lastRead() == '-') {
        CO_CHECK(_parseNumber(&ctx));

        if(outNumber) *outNumber = ctx.outElement.asNumber();
        return co::Result::SUCCESS;
    }

    return co::Result::UNEXPECTED_TOKEN;
}

co::Result co::parseJsonNumber(co::StringView str, JsonNumber* outNumber) {

    if(str.empty()) return Result::UNEXPECTED_END_OF_STREAM;

    _ParseContext ctx = {
        .reader = {},
        .storage = co::LinearAllocator(nullptr, nullptr),
        .tempStorage = {},
        .outElement = {},
        .bufferIndex = 0,
        .bufferLength = str.length(),
        .bufferCapacity = str.length(),
        .buffer = const_cast<char*>(str.data())
    };

    if(ctx.lastRead() >= '0' && ctx.lastRead() <= '9' || ctx.lastRead() == '-') {
        CO_CHECK(_parseNumber(&ctx));

        if(outNumber) *outNumber = ctx.outElement.asNumber();
        return co::Result::SUCCESS;
    }

    return co::Result::UNEXPECTED_TOKEN;
}
