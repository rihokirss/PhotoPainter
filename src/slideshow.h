#pragma once
#include <stdint.h>
#include <time.h>
#include <vector>

namespace slideshow {
// A failed gauge read cannot clear a previously observed low battery.
inline bool powerSaver(bool previous, bool usb, int battery) {
    if (usb) return false;
    if (battery < 0 || battery > 100) return previous;
    return battery < 10;
}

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

// A single NVS write commits the whole plan. The low bits also accept the old interval.
struct Plan {
    uint32_t minutes = 0;
    bool favorites = false, daily = false, quiet = false;
    bool enabled() const { return minutes || daily; }
    uint32_t encode() const {
        return minutes | (uint32_t(favorites) << 16) | (uint32_t(daily) << 17) | (uint32_t(quiet) << 18);
    }
    static Plan decode(uint32_t raw) {
        Plan p;
        p.minutes = raw & 0xffff;
        p.favorites = raw & (1u << 16);
        p.daily = raw & (1u << 17);
        p.quiet = raw & (1u << 18);
        if (p.encode() != raw || !valid(p.minutes) || (p.daily && (p.minutes || !p.favorites))) return {};
        return p;
    }
};

inline tm local(time_t now) {
    tm value{};
    localtime_r(&now, &value);
    return value;
}
inline uint32_t day(time_t now) {
    const auto t = local(now);
    return (t.tm_year + 1900) * 10000 + (t.tm_mon + 1) * 100 + t.tm_mday;
}
inline time_t atHour(tm t, int hour, bool tomorrow) {
    t.tm_hour = hour;
    t.tm_min = t.tm_sec = 0;
    t.tm_mday += tomorrow;
    t.tm_isdst = -1; // Ask the timezone rules for the target day, including DST changes.
    return mktime(&t);
}
inline time_t morning(time_t now, uint32_t lastDay) {
    const auto t = local(now);
    return atHour(t, 8, day(now) == lastDay || t.tm_hour > 8 || (t.tm_hour == 8 && t.tm_min));
}
inline time_t afterQuiet(time_t target) {
    const auto t = local(target);
    if (t.tm_hour < 7) return atHour(t, 7, false);
    // Leave the final minute free for a full e-paper refresh (~31 s).
    if (t.tm_hour >= 23 || (t.tm_hour == 22 && t.tm_min == 59)) return atHour(t, 7, true);
    return target;
}

// Rank IDs by a seeded permutation. Only the cursor and seed need to survive
// sleep. Reversing a new round avoids showing the previous photo twice.
struct Round {
    uint32_t date = 0, seed = 0, last = 0, reverse = 0;
    uint32_t rank(uint32_t id) const {
        uint32_t x = id ^ seed;
        x ^= x >> 16;
        x *= 0x7feb352du;
        x ^= x >> 15;
        x *= 0x846ca68bu;
        x ^= x >> 16;
        return reverse ? ~x : x;
    }
    uint32_t next(const std::vector<uint32_t> &ids, uint32_t current, uint32_t random) {
        uint32_t pick = 0;
        if (last) {
            for (auto id : ids)
                if (rank(id) > rank(last) && id != current && (!pick || rank(id) < rank(pick))) pick = id;
        }
        if (!pick) {
            seed = random;
            reverse = 0;
            uint32_t high = 0;
            for (auto id : ids) {
                if (!pick || rank(id) < rank(pick)) pick = id;
                if (!high || rank(id) > rank(high)) high = id;
            }
            if (pick == current) {
                reverse = 1;
                pick = high;
            }
        }
        last = pick;
        return pick == current ? 0 : pick;
    }
};
inline uint32_t surprise(const std::vector<uint32_t> &ids, uint32_t current, uint32_t random) {
    if (ids.empty()) return 0;
    const size_t n = ids.size() - (current != 0);
    if (!n) return 0;
    size_t index = random % n;
    // The gallery is sorted and current is either zero or one of its IDs.
    if (current && ids[index] >= current) ++index;
    return ids[index];
}
} // namespace slideshow
