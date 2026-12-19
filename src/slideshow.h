#pragma once
#include <stdint.h>

namespace slideshow {
inline bool valid(uint32_t minutes) {
    switch (minutes) {
    case 0:
    case 3:
    case 5:
    case 10:
    case 15:
    case 30:
    case 60:
    case 180:
    case 360:
    case 720:
    case 1440:
        return true;
    default:
        return false;
    }
}
// Unsigned subtraction stays valid across the millis() rollover.
inline uint32_t remaining(uint32_t minutes, uint32_t since, uint32_t now) {
    const uint32_t interval = minutes * 60000u, elapsed = now - since;
    return elapsed < interval ? interval - elapsed : 0;
}
} // namespace slideshow
