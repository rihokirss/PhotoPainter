#pragma once
#include <stdint.h>
#include <string.h>

#define PAINTER_VERSION "1.1.10"
namespace release {
constexpr const char *identity = "PhotoPainter-S3/v" PAINTER_VERSION;
constexpr uint32_t day = 86400;
inline uint32_t untilCheck(uint32_t now, uint32_t last) {
    return !last || now < last || now - last >= day ? 0 : day - (now - last);
}
inline bool powered(bool usb, int battery) {
    return usb || (battery >= 40 && battery <= 100);
}

// Canonical decimal fields, bounded before conversion. Stable X.Y.Z tags only.
inline bool number(const char *&s, char delimiter, uint32_t limit, uint32_t &out) {
    const char *start = s;
    out = 0;
    while (*s >= '0' && *s <= '9') {
        const unsigned digit = *s++ - '0';
        if (out > (limit - digit) / 10) return false;
        out = out * 10 + digit;
    }
    if (s == start || (s - start > 1 && *start == '0') || *s != delimiter) return false;
    ++s;
    return true;
}
inline bool version(const char *&s, char delimiter, uint32_t &code) {
    uint32_t major, minor, patch;
    if (!number(s, '.', 999, major) || !number(s, '.', 999, minor) || !number(s, delimiter, 999, patch))
        return false;
    code = (major * 1000 + minor) * 1000 + patch;
    return true;
}
inline uint32_t current() {
    const char *s = PAINTER_VERSION;
    uint32_t code = 0;
    version(s, 0, code);
    return code;
}
struct Manifest {
    char tag[13]{};
    uint32_t code = 0, size = 0;
    const char *digest = nullptr, *signature = nullptr;
    bool parse(const char *s) {
        const char prefix[] = "PhotoPainter-S3/v";
        if (strncmp(s, prefix, sizeof(prefix) - 1)) return false;
        s += sizeof(prefix) - 1;
        const char *start = s;
        if (!version(s, ' ', code)) return false;
        memcpy(tag, start, s - start - 1);
        tag[s - start - 1] = 0;
        if (!number(s, ' ', 0x270000, size) || size < 256) return false;
        digest = s;
        const char *hex = "0123456789abcdef";
        if (strspn(s, hex) != 64 || s[64] != '\n') return false;
        signature = s + 65;
        const size_t n = strlen(signature);
        return n >= 16 && n <= 148 && !(n % 2) && strspn(signature, hex) == n;
    }
};
} // namespace release
