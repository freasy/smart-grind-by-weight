#pragma once
// In-memory stand-in for the ESP32 Preferences (NVS) calls the profile code uses.
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

struct Preferences {
    std::map<std::string, std::vector<uint8_t>> entries;
    int write_count = 0;

    bool isKey(const char* key) const { return entries.count(key) != 0; }
    size_t getBytesLength(const char* key) { return isKey(key) ? entries[key].size() : 0; }
    size_t getBytes(const char* key, void* buffer, size_t size) {
        const size_t length = getBytesLength(key);
        if (length == 0 || length > size) return 0;
        memcpy(buffer, entries[key].data(), length);
        return length;
    }
    size_t putBytes(const char* key, const void* value, size_t length) {
        const auto* bytes = static_cast<const uint8_t*>(value);
        entries[key].assign(bytes, bytes + length);
        ++write_count;
        return length;
    }

    uint8_t getUChar(const char* key, uint8_t fallback = 0) { return get(key, fallback); }
    size_t putUChar(const char* key, uint8_t value) { return putBytes(key, &value, sizeof(value)); }
    uint16_t getUShort(const char* key, uint16_t fallback = 0) { return get(key, fallback); }
    size_t putUShort(const char* key, uint16_t value) { return putBytes(key, &value, sizeof(value)); }
    int32_t getInt(const char* key, int32_t fallback = 0) { return get(key, fallback); }
    size_t putInt(const char* key, int32_t value) { return putBytes(key, &value, sizeof(value)); }
    float getFloat(const char* key, float fallback = 0.0f) { return get(key, fallback); }

private:
    template <class T>
    T get(const char* key, T fallback) {
        T value = fallback;
        return getBytes(key, &value, sizeof(value)) == sizeof(value) ? value : fallback;
    }
};
