#include <Cobalt/Codec/Json.hpp>

#include <Cobalt/Platform/Logging.hpp>

#include <cmath>

namespace {

co::Result _writeEscapedString(co::Writer writer, co::StringView str) {
    CO_CHECK(writer.writeChar('"'));
    for(char c : str) {
        switch(c) {
            case '"':
            case '\\':
                CO_CHECK(writer.writeChar('\\'));
                CO_CHECK(writer.writeChar(c));
                continue;
            case '\b':
                CO_CHECK(writer.writeString("\\b"));
                continue;
            case '\f':
                CO_CHECK(writer.writeString("\\f"));
                continue;
            case '\n':
                CO_CHECK(writer.writeString("\\n"));
                continue;
            case '\r':
                CO_CHECK(writer.writeString("\\r"));
                continue;
            case '\t':
                CO_CHECK(writer.writeString("\\t"));
                continue;
            default:
                break;
        }
        if(static_cast<unsigned char>(c) < 0x20) {
            CO_ERROR("Cannot escape character ", static_cast<co::i32>(static_cast<unsigned char>(c)), " to encode in JSON string");
            return co::Result::FORMAT_ERROR;
        }
        CO_CHECK(writer.writeChar(c));
    }
    CO_CHECK(writer.writeChar('"'));
    return co::Result::SUCCESS;
}

} // namespace

co::Result co::writeJson(Writer writer, JsonElement element) {

    switch(element.type()) {
        case(co::JsonType::NONE): {
            return writer.writeString("null");
        }
        case(co::JsonType::NUMBER): {
            switch(element.asNumber().type) {
                case(co::JsonNumberType::SIGNED): {
                    return co::writeInt(element.asNumber().intValue, writer);
                }
                case(co::JsonNumberType::UNSIGNED): {
                    return co::writeUint(element.asNumber().uintValue, writer);
                }
                case(co::JsonNumberType::FLOAT): {
                    i32 fpInfo = std::fpclassify(element.asNumber().floatValue);
                    if(fpInfo == FP_INFINITE || fpInfo == FP_NAN) {
                        return writer.writeString("0");
                    }
                    return co::writeFloat(element.asNumber().floatValue, writer);
                }
            }
            break;
        }
        case(co::JsonType::BOOLEAN): {
            if(element.asBoolean()) {
                return writer.writeString("true");
            } else {
                return writer.writeString("false");
            }
        }
        case(co::JsonType::STRING): {
            return _writeEscapedString(writer, element.asString());
        }
        case(co::JsonType::ARRAY): {
            CO_CHECK(writer.writeChar('['));
            usize index = 0;
            for(JsonElement& ele : element.asArray()) {
                if(index++ > 0) {
                    CO_CHECK(writer.writeChar(','));
                }
                CO_CHECK(writeJson(writer, ele));
            }
            CO_CHECK(writer.writeChar(']'));
            return co::Result::SUCCESS;
        }
        case(co::JsonType::OBJECT): {
            CO_CHECK(writer.writeChar('{'));
            usize index = 0;
            for(JsonObject::Entry& ent : element.asObject()) {
                if(index++ > 0) {
                    CO_CHECK(writer.writeChar(','));
                }
                CO_CHECK(_writeEscapedString(writer, ent.key));
                CO_CHECK(writer.writeChar(':'));
                CO_CHECK(writeJson(writer, ent.value));
            }
            CO_CHECK(writer.writeChar('}'));
            return co::Result::SUCCESS;
        }
    }

    return co::Result::INVALID_ARGUMENT;
}
