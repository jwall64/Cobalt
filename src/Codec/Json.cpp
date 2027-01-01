#include <Cobalt/Codec/Json.hpp>

#include <Cobalt/Core/Result.hpp>
#include <Cobalt/Platform/Allocator.hpp>
#include <Cobalt/Utility/StringBuilder.hpp>


const co::JsonElement* co::JsonObject::get(co::StringView key) const {

    if(bucketCount == 0) return nullptr;

    usize bucket = key.hash() % bucketCount;
    for(usize i = 0 ; i < buckets[bucket].count ; i++) {
        Entry& ent = entries[i + buckets[bucket].offset];
        if(ent.key == key) {
            return &ent.value;
        }
    }
    return nullptr;
}

co::JsonElement* co::JsonArray::get(usize index) {
    if(index >= count) return nullptr;
    return elements + index;
}

const co::JsonElement* co::JsonArray::get(usize index) const {
    if(index >= count) return nullptr;
    return elements + index;
}

co::JsonObject co::JsonArray::getObject(usize index) const {
    const JsonElement* element = get(index);
    if(element == nullptr || element->type() != JsonType::OBJECT) return {};
    return element->asObject();
}

co::JsonObject co::JsonArray::getObject(usize index, JsonObject defaultValue) const {
    const JsonElement* element = get(index);
    if(element == nullptr || element->type() != JsonType::OBJECT) return defaultValue;
    return element->asObject();
}

co::JsonArray co::JsonArray::getArray(usize index, JsonArray defaultValue) const {
    const JsonElement* element = get(index);
    if(element == nullptr || element->type() != JsonType::ARRAY) return defaultValue;
    return element->asArray();
}

co::StringView co::JsonArray::getString(usize index, StringView defaultValue) const {
    const JsonElement* element = get(index);
    if(element == nullptr || element->type() != JsonType::STRING) return defaultValue;
    return element->asString();
}

co::JsonNumber co::JsonArray::getNumber(usize index, JsonNumber defaultValue) const { 
    const JsonElement* element = get(index);
    if(element == nullptr || element->type() != JsonType::NUMBER) return defaultValue;
    return element->asNumber();
}

bool co::JsonArray::getBoolean(usize index, bool defaultValue) const {
    const JsonElement* element = get(index);
    if(element == nullptr || element->type() != JsonType::BOOLEAN) return defaultValue;
    return element->asBoolean();
}


co::JsonObject co::JsonObject::getObject(StringView key, JsonObject defaultValue) const {
    const JsonElement* element = get(key);
    if(element == nullptr || element->type() != JsonType::OBJECT) return defaultValue;
    return element->asObject();
}

co::JsonArray co::JsonObject::getArray(StringView key, JsonArray defaultValue) const {
    const JsonElement* element = get(key);
    if(element == nullptr || element->type() != JsonType::ARRAY) return defaultValue;
    return element->asArray();
}

co::StringView co::JsonObject::getString(StringView key, StringView defaultValue) const {
    const JsonElement* element = get(key);
    if(element == nullptr || element->type() != JsonType::STRING) return defaultValue;
    return element->asString();
}

co::JsonNumber co::JsonObject::getNumber(StringView key, JsonNumber defaultValue) const { 
    const JsonElement* element = get(key);
    if(element == nullptr || element->type() != JsonType::NUMBER) return defaultValue;
    return element->asNumber();
}

bool co::JsonObject::getBoolean(StringView key, bool defaultValue) const {
    const JsonElement* element = get(key);
    if(element == nullptr || element->type() != JsonType::BOOLEAN) return defaultValue;
    return element->asBoolean();
}
