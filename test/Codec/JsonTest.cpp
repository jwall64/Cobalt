#include <gtest/gtest.h>

#include <Cobalt/Codec/Json.hpp>
#include <Cobalt/Platform/Allocator.hpp>

#include <string>

namespace {

co::StringView sv(const char* s) {
    return co::StringView(s);
}

} // namespace

TEST(JsonTest, ParsePrimitives) {
    char storageBuf[4096];
    co::InPlaceAllocator storage(storageBuf, sizeof(storageBuf));

    co::JsonElement el;

    ASSERT_EQ(co::parseJson(sv("null"), storage, &el).value, co::Result::SUCCESS);
    EXPECT_EQ(el.type(), co::JsonType::NONE);

    ASSERT_EQ(co::parseJson(sv("true"), storage, &el).value, co::Result::SUCCESS);
    EXPECT_EQ(el.type(), co::JsonType::BOOLEAN);
    EXPECT_TRUE(el.asBoolean());

    ASSERT_EQ(co::parseJson(sv("false"), storage, &el).value, co::Result::SUCCESS);
    EXPECT_EQ(el.type(), co::JsonType::BOOLEAN);
    EXPECT_FALSE(el.asBoolean());
}

TEST(JsonTest, ParseStringsAndEscapes) {
    char storageBuf[4096];
    co::InPlaceAllocator storage(storageBuf, sizeof(storageBuf));

    co::JsonElement el;
    ASSERT_EQ(co::parseJson(sv("\"hello\""), storage, &el).value, co::Result::SUCCESS);
    ASSERT_EQ(el.type(), co::JsonType::STRING);
    EXPECT_EQ(std::string(el.asString().data(), el.asString().length()), "hello");

    // Escapes
    ASSERT_EQ(co::parseJson(sv("\"a\\n\\t\\\"\\\\b\""), storage, &el).value, co::Result::SUCCESS);
    ASSERT_EQ(el.type(), co::JsonType::STRING);
    EXPECT_EQ(std::string(el.asString().data(), el.asString().length()), "a\n\t\"\\b");

    // Unicode escape
    ASSERT_EQ(co::parseJson(sv("\"\\u0041\\u0024\""), storage, &el).value, co::Result::SUCCESS);
    EXPECT_EQ(std::string(el.asString().data(), el.asString().length()), "A$");

    // Surrogate pair: U+1F600 GRINNING FACE 😀 = D83D DE00
    ASSERT_EQ(co::parseJson(sv("\"\\uD83D\\uDE00\""), storage, &el).value, co::Result::SUCCESS);
    EXPECT_EQ(std::string(el.asString().data(), el.asString().length()), "\xF0\x9F\x98\x80");
}

TEST(JsonTest, ParseNumbers) {
    char storageBuf[4096];
    co::InPlaceAllocator storage(storageBuf, sizeof(storageBuf));

    co::JsonElement el;
    ASSERT_EQ(co::parseJson(sv("0"), storage, &el).value, co::Result::SUCCESS);
    ASSERT_EQ(el.type(), co::JsonType::NUMBER);
    EXPECT_EQ(el.asInt(), 0);
    EXPECT_EQ(el.asUint(), 0u);

    ASSERT_EQ(co::parseJson(sv("42"), storage, &el).value, co::Result::SUCCESS);
    EXPECT_EQ(el.asUint(), 42u);
    EXPECT_EQ(el.asInt(), 42);

    ASSERT_EQ(co::parseJson(sv("-17"), storage, &el).value, co::Result::SUCCESS);
    EXPECT_EQ(el.asInt(), -17);

    ASSERT_EQ(co::parseJson(sv("3.5"), storage, &el).value, co::Result::SUCCESS);
    EXPECT_DOUBLE_EQ(el.asFloat(), 3.5);

    ASSERT_EQ(co::parseJson(sv("-0.25"), storage, &el).value, co::Result::SUCCESS);
    EXPECT_DOUBLE_EQ(el.asFloat(), -0.25);

    // Exponents
    ASSERT_EQ(co::parseJson(sv("1e3"), storage, &el).value, co::Result::SUCCESS);
    EXPECT_DOUBLE_EQ(el.asFloat(), 1000.0);

    ASSERT_EQ(co::parseJson(sv("1E+2"), storage, &el).value, co::Result::SUCCESS);
    EXPECT_DOUBLE_EQ(el.asFloat(), 100.0);

    ASSERT_EQ(co::parseJson(sv("5e-1"), storage, &el).value, co::Result::SUCCESS);
    EXPECT_DOUBLE_EQ(el.asFloat(), 0.5);

    ASSERT_EQ(co::parseJson(sv("1.5e2"), storage, &el).value, co::Result::SUCCESS);
    EXPECT_DOUBLE_EQ(el.asFloat(), 150.0);

    ASSERT_EQ(co::parseJson(sv("0.25e1"), storage, &el).value, co::Result::SUCCESS);
    EXPECT_DOUBLE_EQ(el.asFloat(), 2.5);

    ASSERT_EQ(co::parseJson(sv("-2.5E-1"), storage, &el).value, co::Result::SUCCESS);
    EXPECT_DOUBLE_EQ(el.asFloat(), -0.25);
}

TEST(JsonTest, JsonNumberConversions) {
    co::JsonNumber u;
    u.type = co::JsonNumberType::UNSIGNED;
    u.uintValue = 42;
    EXPECT_EQ(u.asUint(), 42u);
    EXPECT_EQ(u.asInt(), 42);
    EXPECT_DOUBLE_EQ(u.asFloat(), 42.0);

    co::JsonNumber s;
    s.type = co::JsonNumberType::SIGNED;
    s.intValue = -7;
    EXPECT_EQ(s.asInt(), -7);
    EXPECT_DOUBLE_EQ(s.asFloat(), -7.0);

    co::JsonNumber bigU;
    bigU.type = co::JsonNumberType::UNSIGNED;
    bigU.uintValue = 5000000000ull;
    EXPECT_EQ(bigU.asUint(), 5000000000ull);
    EXPECT_EQ(bigU.asInt(), static_cast<co::i64>(5000000000ull));

    co::JsonNumber f;
    f.type = co::JsonNumberType::FLOAT;
    f.floatValue = 3.9;
    EXPECT_EQ(f.asInt(), 3);
    EXPECT_EQ(f.asUint(), 3u);
    EXPECT_DOUBLE_EQ(f.asFloat(), 3.9);
}

TEST(JsonTest, ParseArrayAndAccessors) {
    char storageBuf[8192];
    co::InPlaceAllocator storage(storageBuf, sizeof(storageBuf));

    co::JsonElement el;
    ASSERT_EQ(co::parseJson(sv("[1, \"two\", true, null, {\"a\": 1}, [2]]"), storage, &el).value, co::Result::SUCCESS);
    ASSERT_EQ(el.type(), co::JsonType::ARRAY);

    co::JsonArray arr = el.asArray();
    ASSERT_EQ(arr.count, 6u);

    EXPECT_EQ(arr.get(0)->asInt(), 1);
    EXPECT_EQ(std::string(arr.getString(1).data(), arr.getString(1).length()), "two");
    EXPECT_TRUE(arr.getBoolean(2));
    EXPECT_EQ(arr.get(3)->type(), co::JsonType::NONE);

    co::JsonObject obj = arr.getObject(4);
    EXPECT_EQ(obj.getNumber("a").asInt(), 1);

    co::JsonArray nested = arr.getArray(5);
    ASSERT_EQ(nested.count, 1u);
    EXPECT_EQ(nested.get(0)->asInt(), 2);

    // Defaults / missing
    EXPECT_EQ(arr.get(99), nullptr);
    EXPECT_EQ(std::string(arr.getString(99, sv("d")).data(), arr.getString(99, sv("d")).length()), "d");
    EXPECT_EQ(arr.getBoolean(99, true), true);
    co::JsonNumber defNum;
    defNum.type = co::JsonNumberType::SIGNED;
    defNum.intValue = 7;
    EXPECT_EQ(arr.getNumber(99, defNum).asInt(), 7);
    EXPECT_EQ(arr.getArray(99).count, 0u);
    EXPECT_EQ(arr.getObject(99).entryCount, 0u);
}

TEST(JsonTest, ParseObjectAndAccessors) {
    char storageBuf[8192];
    co::InPlaceAllocator storage(storageBuf, sizeof(storageBuf));

    co::JsonElement el;
    const char* json = "{\"name\":\"cobalt\",\"count\":3,\"ok\":true,\"pi\":3.14,\"arr\":[1],\"obj\":{\"x\":9}}";
    ASSERT_EQ(co::parseJson(sv(json), storage, &el).value, co::Result::SUCCESS);
    ASSERT_EQ(el.type(), co::JsonType::OBJECT);

    co::JsonObject obj = el.asObject();
    EXPECT_TRUE(obj.has("name"));
    EXPECT_FALSE(obj.has("missing"));

    EXPECT_EQ(std::string(obj.getString("name").data(), obj.getString("name").length()), "cobalt");
    EXPECT_EQ(obj.getNumber("count").asInt(), 3);
    EXPECT_TRUE(obj.getBoolean("ok"));
    EXPECT_DOUBLE_EQ(obj.getNumber("pi").asFloat(), 3.14);

    co::JsonArray arr = obj.getArray("arr");
    ASSERT_EQ(arr.count, 1u);
    EXPECT_EQ(arr.get(0)->asInt(), 1);

    co::JsonObject nested = obj.getObject("obj");
    EXPECT_EQ(nested.getNumber("x").asInt(), 9);

    // Defaults for missing/wrong type
    EXPECT_EQ(std::string(obj.getString("missing", sv("def")).data(), obj.getString("missing", sv("def")).length()), "def");
    EXPECT_EQ(obj.getBoolean("missing", true), true);
    co::JsonNumber defNum;
    defNum.type = co::JsonNumberType::SIGNED;
    defNum.intValue = 5;
    EXPECT_EQ(obj.getNumber("missing", defNum).asInt(), 5);
    EXPECT_EQ(obj.getArray("missing").count, 0u);
    EXPECT_EQ(obj.getObject("missing").entryCount, 0u);
    // wrong type returns default
    EXPECT_EQ(std::string(obj.getString("count", sv("nope")).data(), obj.getString("count", sv("nope")).length()), "nope");
}

TEST(JsonTest, ParseNestedAndWhitespace) {
    char storageBuf[8192];
    co::InPlaceAllocator storage(storageBuf, sizeof(storageBuf));

    const char* json = " \n\t { \"a\" : [ { \"b\" : -2 } ,  false ] } \r\n";
    co::JsonElement el;
    ASSERT_EQ(co::parseJson(sv(json), storage, &el).value, co::Result::SUCCESS);
    co::JsonObject root = el.asObject();
    co::JsonArray a = root.getArray("a");
    ASSERT_EQ(a.count, 2u);
    EXPECT_EQ(a.getObject(0).getNumber("b").asInt(), -2);
    EXPECT_FALSE(a.getBoolean(1));
}

TEST(JsonTest, ParseEmptyContainers) {
    char storageBuf[4096];
    co::InPlaceAllocator storage(storageBuf, sizeof(storageBuf));

    co::JsonElement el;
    ASSERT_EQ(co::parseJson(sv("[]"), storage, &el).value, co::Result::SUCCESS);
    EXPECT_EQ(el.type(), co::JsonType::ARRAY);
    EXPECT_EQ(el.asArray().count, 0u);

    ASSERT_EQ(co::parseJson(sv("{}"), storage, &el).value, co::Result::SUCCESS);
    EXPECT_EQ(el.type(), co::JsonType::OBJECT);
    EXPECT_EQ(el.asObject().entryCount, 0u);
}

TEST(JsonTest, ParseWithTempStorageArray) {
    char storageBuf[8192];
    char tempBuf[8192];
    co::InPlaceAllocator storage(storageBuf, sizeof(storageBuf));
    co::InPlaceAllocator temp(tempBuf, sizeof(tempBuf));

    co::JsonElement el;
    co::Optional<co::LinearAllocator> tempOpt(temp.asAllocator());
    ASSERT_EQ(co::parseJson(sv("[10, 20, 30, 40]"), storage, &el, tempOpt).value,
              co::Result::SUCCESS);
    ASSERT_EQ(el.type(), co::JsonType::ARRAY);
    co::JsonArray arr = el.asArray();
    ASSERT_EQ(arr.count, 4u);
    EXPECT_EQ(arr.get(0)->asInt(), 10);
    EXPECT_EQ(arr.get(1)->asInt(), 20);
    EXPECT_EQ(arr.get(2)->asInt(), 30);
    EXPECT_EQ(arr.get(3)->asInt(), 40);
}

TEST(JsonTest, ParseWithTempStorageObject) {
    char storageBuf[8192];
    char tempBuf[8192];
    co::InPlaceAllocator storage(storageBuf, sizeof(storageBuf));
    co::InPlaceAllocator temp(tempBuf, sizeof(tempBuf));

    co::JsonElement el;
    co::Optional<co::LinearAllocator> tempOpt(temp.asAllocator());
    ASSERT_EQ(co::parseJson(sv("{\"k1\":1,\"k2\":2,\"k3\":3}"), storage, &el, tempOpt).value,
              co::Result::SUCCESS);
    ASSERT_EQ(el.type(), co::JsonType::OBJECT);
    co::JsonObject obj = el.asObject();
    EXPECT_EQ(obj.getNumber("k1").asInt(), 1);
    EXPECT_EQ(obj.getNumber("k2").asInt(), 2);
    EXPECT_EQ(obj.getNumber("k3").asInt(), 3);
}

TEST(JsonTest, ParseJsonNumber) {
    co::JsonNumber n{};
    ASSERT_EQ(co::parseJsonNumber(sv("123"), &n).value, co::Result::SUCCESS);
    EXPECT_EQ(n.type, co::JsonNumberType::UNSIGNED);
    EXPECT_EQ(n.uintValue, 123u);

    ASSERT_EQ(co::parseJsonNumber(sv("-42"), &n).value, co::Result::SUCCESS);
    EXPECT_EQ(n.type, co::JsonNumberType::SIGNED);
    EXPECT_EQ(n.intValue, -42);

    ASSERT_EQ(co::parseJsonNumber(sv("6.25"), &n).value, co::Result::SUCCESS);
    EXPECT_EQ(n.type, co::JsonNumberType::FLOAT);
    EXPECT_DOUBLE_EQ(n.floatValue, 6.25);

    ASSERT_EQ(co::parseJsonNumber(sv("1.5e2"), &n).value, co::Result::SUCCESS);
    EXPECT_EQ(n.type, co::JsonNumberType::FLOAT);
    EXPECT_DOUBLE_EQ(n.floatValue, 150.0);

    EXPECT_NE(co::parseJsonNumber(sv("nope"), &n).value, co::Result::SUCCESS);
    EXPECT_NE(co::parseJsonNumber(sv(""), &n).value, co::Result::SUCCESS);
}

TEST(JsonTest, InvalidInputs) {
    char storageBuf[4096];
    co::InPlaceAllocator storage(storageBuf, sizeof(storageBuf));
    co::JsonElement el;

    EXPECT_NE(co::parseJson(sv(""), storage, &el).value, co::Result::SUCCESS);
    EXPECT_NE(co::parseJson(sv("{"), storage, &el).value, co::Result::SUCCESS);
    EXPECT_NE(co::parseJson(sv("[1,]"), storage, &el).value, co::Result::SUCCESS); // trailing comma invalid
    EXPECT_NE(co::parseJson(sv("\"abc"), storage, &el).value, co::Result::SUCCESS);
    EXPECT_NE(co::parseJson(sv("tru"), storage, &el).value, co::Result::SUCCESS);
    EXPECT_NE(co::parseJson(sv("-"), storage, &el).value, co::Result::SUCCESS);
}

namespace {

struct CaptureWriter {
    std::string out;
    bool failAfter = false;
    size_t failLimit = 0;
    size_t written = 0;

    static co::Result writeFn(void* impl, const void* data, co::usize length, co::usize* bytesWritten) noexcept {
        auto* self = static_cast<CaptureWriter*>(impl);
        if(self->failAfter && self->written >= self->failLimit) {
            if(bytesWritten) *bytesWritten = 0;
            return co::Result::IO_ERROR;
        }
        co::usize toWrite = length;
        if(self->failAfter && self->written + toWrite > self->failLimit) {
            toWrite = self->failLimit - self->written;
        }
        self->out.append(static_cast<const char*>(data), static_cast<size_t>(toWrite));
        self->written += toWrite;
        if(bytesWritten) *bytesWritten = toWrite;
        if(toWrite < length) return co::Result::IO_ERROR;
        return co::Result::SUCCESS;
    }

    co::Writer writer() {
        return co::Writer{ this, &CaptureWriter::writeFn };
    }
};

std::string writeToString(const co::JsonElement& el) {
    CaptureWriter cap;
    co::Result r = co::writeJson(cap.writer(), el);
    EXPECT_EQ(r.value, co::Result::SUCCESS);
    return cap.out;
}

} // namespace

TEST(JsonWriterTest, WritesPrimitives) {
    EXPECT_EQ(writeToString(co::JsonElement()), "null");
    EXPECT_EQ(writeToString(co::JsonElement(true)), "true");
    EXPECT_EQ(writeToString(co::JsonElement(false)), "false");
}

TEST(JsonWriterTest, WritesNumbers) {
    EXPECT_EQ(writeToString(co::JsonElement(co::i64(-42))), "-42");
    EXPECT_EQ(writeToString(co::JsonElement(co::u64(42))), "42");
    EXPECT_EQ(writeToString(co::JsonElement(co::i32(-7))), "-7");
    EXPECT_EQ(writeToString(co::JsonElement(co::u32(7))), "7");

    // float
    std::string f = writeToString(co::JsonElement(3.5));
    co::JsonNumber n{};
    ASSERT_EQ(co::parseJsonNumber(co::StringView(f.data(), f.size(), true), &n).value, co::Result::SUCCESS);
    EXPECT_DOUBLE_EQ(n.asFloat(), 3.5);

    // NaN / Inf become 0
    co::JsonNumber nanNum; nanNum.type = co::JsonNumberType::FLOAT; nanNum.floatValue = std::numeric_limits<double>::quiet_NaN();
    EXPECT_EQ(writeToString(co::JsonElement(nanNum)), "0");
    co::JsonNumber infNum; infNum.type = co::JsonNumberType::FLOAT; infNum.floatValue = std::numeric_limits<double>::infinity();
    EXPECT_EQ(writeToString(co::JsonElement(infNum)), "0");
    co::JsonNumber ninfNum; ninfNum.type = co::JsonNumberType::FLOAT; ninfNum.floatValue = -std::numeric_limits<double>::infinity();
    EXPECT_EQ(writeToString(co::JsonElement(ninfNum)), "0");
}

TEST(JsonWriterTest, WritesStringsWithEscapes) {
    EXPECT_EQ(writeToString(co::JsonElement(co::StringView("hello"))), "\"hello\"");
    EXPECT_EQ(writeToString(co::JsonElement(co::StringView("a\n\t\"\\b"))), "\"a\\n\\t\\\"\\\\b\"");
    EXPECT_EQ(writeToString(co::JsonElement(co::StringView("line\r\n"))), "\"line\\r\\n\"");

    char ctrl[2] = { static_cast<char>(0x01), '\0' };
    CaptureWriter cap;
    co::Result r = co::writeJson(cap.writer(), co::JsonElement(co::StringView(ctrl, 1)));
    EXPECT_EQ(r.value, co::Result::FORMAT_ERROR);
}

TEST(JsonWriterTest, WritesArraysAndObjects) {
    // Build array manually
    co::JsonElement elems[3];
    elems[0] = co::JsonElement(co::u64(1));
    elems[1] = co::JsonElement(co::StringView("two"));
    elems[2] = co::JsonElement(false);
    co::JsonArray arr{ elems, 3 };
    EXPECT_EQ(writeToString(co::JsonElement(arr)), "[1,\"two\",false]");

    // Object
    co::JsonObject::Entry entries[2];
    entries[0].key = sv("a");
    entries[0].value = co::JsonElement(co::i64(1));
    entries[1].key = sv("b");
    entries[1].value = co::JsonElement(co::StringView("x"));
    co::JsonObject::Bucket buckets[1];
    buckets[0].offset = 0;
    buckets[0].count = 2;
    co::JsonObject obj{ entries, 2, buckets, 1 };
    EXPECT_EQ(writeToString(co::JsonElement(obj)), "{\"a\":1,\"b\":\"x\"}");

    // Empty containers
    co::JsonArray emptyArr{ nullptr, 0 };
    EXPECT_EQ(writeToString(co::JsonElement(emptyArr)), "[]");
    co::JsonObject emptyObj{ nullptr, 0, nullptr, 0 };
    EXPECT_EQ(writeToString(co::JsonElement(emptyObj)), "{}");
}

TEST(JsonWriterTest, RoundTrip) {
    char storageBuf[8192];
    co::InPlaceAllocator storage(storageBuf, sizeof(storageBuf));

    const char* json = "{\"name\":\"cobalt\",\"nums\":[1,2,3],\"ok\":true,\"nested\":{\"x\":\"y\"},\"n\":null}";
    co::JsonElement el;
    ASSERT_EQ(co::parseJson(sv(json), storage, &el).value, co::Result::SUCCESS);

    std::string out = writeToString(el);

    // Parse the output and verify structure
    char storageBuf2[8192];
    co::InPlaceAllocator storage2(storageBuf2, sizeof(storageBuf2));
    co::JsonElement el2;
    ASSERT_EQ(co::parseJson(co::StringView(out.data(), out.size(), true), storage2, &el2).value, co::Result::SUCCESS);
    ASSERT_EQ(el2.type(), co::JsonType::OBJECT);
    co::JsonObject obj = el2.asObject();
    EXPECT_EQ(std::string(obj.getString("name").data(), obj.getString("name").length()), "cobalt");
    EXPECT_TRUE(obj.getBoolean("ok"));
    EXPECT_EQ(obj.get("n")->type(), co::JsonType::NONE);
    co::JsonArray nums = obj.getArray("nums");
    ASSERT_EQ(nums.count, 3u);
    EXPECT_EQ(nums.get(0)->asInt(), 1);
    EXPECT_EQ(nums.get(2)->asInt(), 3);
    EXPECT_EQ(std::string(obj.getObject("nested").getString("x").data(), obj.getObject("nested").getString("x").length()), "y");
}

TEST(JsonWriterTest, EscapesObjectKeys) {
    co::JsonObject::Entry entries[1];
    entries[0].key = sv("a\"b\\c");
    entries[0].value = co::JsonElement(co::i64(1));
    co::JsonObject::Bucket buckets[1];
    buckets[0].offset = 0;
    buckets[0].count = 1;
    co::JsonObject obj{ entries, 1, buckets, 1 };

    std::string out = writeToString(co::JsonElement(obj));
    EXPECT_EQ(out, "{\"a\\\"b\\\\c\":1}");
}

TEST(JsonWriterTest, PropagatesWriterErrors) {
    CaptureWriter cap;
    cap.failAfter = true;
    cap.failLimit = 0;

    EXPECT_NE(co::writeJson(cap.writer(), co::JsonElement(co::StringView("hello"))).value, co::Result::SUCCESS);
    EXPECT_NE(co::writeJson(cap.writer(), co::JsonElement(co::u64(123))).value, co::Result::SUCCESS);
    EXPECT_NE(co::writeJson(cap.writer(), co::JsonElement(true)).value, co::Result::SUCCESS);
    EXPECT_NE(co::writeJson(cap.writer(), co::JsonElement()).value, co::Result::SUCCESS);

    co::JsonElement elems[2];
    elems[0] = co::JsonElement(co::u64(1));
    elems[1] = co::JsonElement(co::u64(2));
    co::JsonArray arr{ elems, 2 };
    EXPECT_NE(co::writeJson(cap.writer(), co::JsonElement(arr)).value, co::Result::SUCCESS);

    co::JsonObject::Entry entries[1];
    entries[0].key = sv("k");
    entries[0].value = co::JsonElement(co::u64(1));
    co::JsonObject::Bucket buckets[1];
    buckets[0].offset = 0; buckets[0].count = 1;
    co::JsonObject obj{ entries, 1, buckets, 1 };
    EXPECT_NE(co::writeJson(cap.writer(), co::JsonElement(obj)).value, co::Result::SUCCESS);
}
