#pragma once

#include <Cobalt/Core/Types.hpp>
#include <Cobalt/Core/String.hpp>
#include <Cobalt/Core/Assert.hpp>
#include <Cobalt/Platform/Allocator.hpp>
#include <Cobalt/Utility/FunctionRef.hpp>
#include <Cobalt/Utility/Optional.hpp>


namespace co {


enum class JsonType {
    NONE,
    NUMBER,
    BOOLEAN,
    STRING,
    ARRAY,
    OBJECT
};

enum class JsonNumberType {
    SIGNED,
    UNSIGNED,
    FLOAT
};


struct CO_API JsonNumber {
    JsonNumberType type;
    union {
        u64 uintValue;
        i64 intValue;
        f64 floatValue;
    };

    u64 asUint() const noexcept {
        switch(type) {
            case JsonNumberType::SIGNED: return static_cast<u64>(intValue);
            case JsonNumberType::UNSIGNED: return uintValue;
            case JsonNumberType::FLOAT: return static_cast<u64>(floatValue);
        }
        return 0;
    }

    i64 asInt() const noexcept {
        switch(type) {
            case JsonNumberType::SIGNED: return intValue;
            case JsonNumberType::UNSIGNED: return static_cast<i64>(uintValue);
            case JsonNumberType::FLOAT: return static_cast<i64>(floatValue);
        }
        return 0;
    }

    f64 asFloat() const noexcept {
        switch(type) {
            case JsonNumberType::SIGNED: return static_cast<f64>(intValue);
            case JsonNumberType::UNSIGNED: return static_cast<f64>(uintValue);
            case JsonNumberType::FLOAT: return floatValue;
        }
        return 0.0;
    }
};

struct CO_API JsonObject;
struct CO_API JsonElement;
struct CO_API JsonArray {
    JsonElement* elements;
    usize count;

    JsonElement* get(usize index);
    const JsonElement* get(usize index) const;

    JsonElement& operator[](usize index);
    const JsonElement& operator[](usize index) const;

    inline JsonElement* begin() { return elements; }
    JsonElement* end();

    inline const JsonElement* begin() const { return elements; }
    const JsonElement* end() const;

    JsonObject getObject(usize index) const;
    JsonObject getObject(usize index, JsonObject defaultValue) const;
    JsonArray getArray(usize index, JsonArray defaultValue={}) const;
    StringView getString(usize index, StringView defaultValue={}) const;
    JsonNumber getNumber(usize index, JsonNumber defaultValue={}) const;
    bool getBoolean(usize index, bool defaultValue=false) const;
};

struct CO_API JsonObject {
    struct Entry;
    struct Bucket {
        usize offset;
        usize count;
    };

    Entry* entries;
    usize entryCount;

    Bucket* buckets;
    usize bucketCount;

    const JsonElement* get(StringView key) const;
    bool has(StringView key) const { return get(key) != nullptr; }

    inline Entry* begin() { return entries; }
    Entry* end();

    inline const Entry* begin() const { return entries; }
    const Entry* end() const;

    JsonObject getObject(StringView key, JsonObject defaultValue={}) const;
    JsonArray getArray(StringView key, JsonArray defaultValue={}) const;
    StringView getString(StringView key, StringView defaultValue={}) const;
    JsonNumber getNumber(StringView key, JsonNumber defaultValue={}) const;
    bool getBoolean(StringView key, bool defaultValue=false) const;
};

class CO_API JsonElement {
public:

    JsonElement() :
        _mType(JsonType::NONE),
        object{}
    {} 

    JsonElement(const JsonElement& other) noexcept = default;
    JsonElement& operator=(const JsonElement& other) noexcept = default;

    JsonElement(JsonNumber number) :
        _mType(JsonType::NUMBER),
        number(number)
    {}

    JsonElement(u64 uint) :
        _mType(JsonType::NUMBER),
        number{ .type = JsonNumberType::UNSIGNED, .uintValue = uint }
    {}
    
    JsonElement(u32 uint) :
        _mType(JsonType::NUMBER),
        number{ .type = JsonNumberType::UNSIGNED, .uintValue = uint }
    {}

    JsonElement(i64 sint) :
        _mType(JsonType::NUMBER),
        number{ .type = JsonNumberType::SIGNED, .intValue = sint }
    {}

    JsonElement(i32 sint) :
        _mType(JsonType::NUMBER),
        number{ .type = JsonNumberType::SIGNED, .intValue = sint }
    {}

    JsonElement(f64 dbl) :
        _mType(JsonType::NUMBER),
        number{ .type = JsonNumberType::FLOAT, .floatValue = dbl }
    {}

    JsonElement(bool boolean) :
        _mType(JsonType::BOOLEAN),
        boolean(boolean)
    {}
    
    JsonElement(StringView string) :
        _mType(JsonType::STRING),
        string(string)
    {}
 
    JsonElement(const char* string) :
        _mType(JsonType::STRING),
        string(string)
    {}

    JsonElement(const JsonArray& array) :
        _mType(JsonType::ARRAY),
        array(array)
    {}

    JsonElement(const JsonObject& object) :
        _mType(JsonType::OBJECT),
        object(object)
    {}

    inline JsonType type() const noexcept {
        return _mType;
    }

    inline JsonObject asObject(JsonObject defaultValue = {}) const noexcept {
        if(_mType == JsonType::OBJECT) return object;
        return defaultValue;
    }

    inline JsonArray asArray(JsonArray defaultValue = {}) const noexcept {
        if(_mType == JsonType::ARRAY) return array;
        return defaultValue;
    }

    inline JsonNumber asNumber(JsonNumber defaultValue = {}) const noexcept {
        if(_mType == JsonType::NUMBER) return number;
        return defaultValue;
    }

    inline i64 asInt(i64 defaultValue = {}) const noexcept {
        if(_mType == JsonType::NUMBER) return number.asInt();
        return defaultValue;
    }

    inline u64 asUint(u64 defaultValue = {}) const noexcept {
        if(_mType == JsonType::NUMBER) return number.asUint();
        return defaultValue;
    }

    inline f64 asFloat(f64 defaultValue = {}) const noexcept {
        if(_mType == JsonType::NUMBER) return number.asFloat();
        return defaultValue;
    }

    inline StringView asString(StringView defaultValue = {}) const noexcept {
        if(_mType == JsonType::STRING) return string;
        return defaultValue;
    }

    inline bool asBoolean(bool defaultValue = false) const noexcept {
        if(_mType == JsonType::BOOLEAN) return boolean;
        return defaultValue;
    }

private:
    JsonType _mType;
    union {
        JsonNumber number;
        bool boolean;
        StringView string;
        JsonArray array;
        JsonObject object;
    };
};

struct JsonObject::Entry {
    StringView key;
    JsonElement value;
};


inline JsonElement& JsonArray::operator[](usize index) {
    CO_ASSERT(index < count);
    return elements[index];
}

inline const JsonElement& JsonArray::operator[](usize index) const {
    CO_ASSERT(index < count);
    return elements[index];
}

inline JsonElement* JsonArray::end() {
    return elements + count;
}
inline const JsonElement* JsonArray::end() const {
    return elements + count;
}

inline JsonObject::Entry* JsonObject::end() {
    return entries + entryCount;
}
inline const JsonObject::Entry* JsonObject::end() const {
    return entries + entryCount;
}

Result CO_API parseJson(Reader reader, LinearAllocator storage, JsonElement* outElement, Optional<LinearAllocator> tempStorage = {}, bool retainOrder = false);
Result CO_API parseJson(StringView string, LinearAllocator storage, JsonElement* outElement, Optional<LinearAllocator> tempStorage = {}, bool retainOrder = false);
Result CO_API parseJsonNumber(Reader reader, JsonNumber* outNumber);
Result CO_API parseJsonNumber(StringView string, JsonNumber* outNumber);

Result CO_API writeJson(Writer writer, JsonElement element);

inline Result CO_API write(JsonElement element, Writer writer) { return writeJson(writer, element); }
inline Result CO_API write(JsonArray element, Writer writer) { return writeJson(writer, element); }
inline Result CO_API write(JsonObject element, Writer writer) { return writeJson(writer, element); }


} // namespace co
