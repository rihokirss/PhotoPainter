#pragma once
#include <cstdint>
#include <cstdlib>
#include <string>

namespace trash {
constexpr uint32_t retention = 30u * 24 * 60 * 60;
constexpr uint32_t earliest = 1700000000;
inline bool validTime(uint32_t now) {
    return now >= earliest && now <= UINT32_MAX - retention;
}
inline bool expired(uint32_t removed, uint32_t now) {
    return validTime(removed) && validTime(now) && now >= removed && now - removed >= retention;
}
// The JPEG itself is renamed once. No separate index or copy needs recovery after power loss.
inline std::string name(uint32_t id, uint32_t removed) {
    return std::to_string(id) + "." + std::to_string(removed) + ".trash";
}
inline bool parse(const char *file, uint32_t &id, uint32_t &removed) {
    char *end;
    id = strtoul(file, &end, 10);
    if (!id || id == UINT32_MAX || *end != '.') return false;
    removed = strtoul(end + 1, &end, 10);
    return validTime(removed) && name(id, removed) == file;
}
} // namespace trash
