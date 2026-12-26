#include "slideshow.h"
#include <cassert>
#include <cstdlib>
#include <set>

using namespace slideshow;

static time_t stamp(int month, int date, int hour, int minute = 0, int second = 0) {
    tm parts{};
    parts.tm_year = 126;
    parts.tm_mon = month - 1;
    parts.tm_mday = date;
    parts.tm_hour = hour;
    parts.tm_min = minute;
    parts.tm_sec = second;
    parts.tm_isdst = -1;
    return mktime(&parts);
}

int main() {
    setenv("TZ", "EET-2EEST,M3.5.0/3,M10.5.0/4", 1);
    tzset();
    for (int level = 0; level <= 100; ++level) {
        assert(powerSaver(false, false, level) == (level < 10));
        assert(powerSaver(true, false, level) == (level < 10));
        assert(!powerSaver(true, true, level));
    }
    assert(!powerSaver(false, false, -1));
    assert(powerSaver(true, false, -1) && powerSaver(true, false, 255));
    assert(!powerSaver(true, true, -1));
    assert(!Plan::decode(0).enabled());
    assert(Plan::decode(15).minutes == 15); // Existing interval, no new features enabled.
    for (unsigned flags = 0; flags < 8; ++flags) {
        for (auto interval : {0u, 3u, 15u, 1440u}) {
            const uint32_t raw = interval | (flags << 16);
            const auto plan = Plan::decode(raw);
            const bool allowed = !(flags & 2) || (!interval && (flags & 1));
            assert(plan.encode() == (allowed ? raw : 0));
        }
    }
    assert(!Plan::decode(0x80000003u).enabled() && !Plan::decode(2).enabled());
    const time_t midnight = stamp(12, 19, 0), seven = stamp(12, 19, 7), eight = stamp(12, 19, 8);
    assert(afterQuiet(midnight - 3661) == midnight - 3661);
    assert(afterQuiet(midnight - 3660) == seven);
    assert(afterQuiet(midnight - 3600) == seven);
    assert(afterQuiet(midnight) == seven && afterQuiet(seven - 1) == seven && afterQuiet(seven) == seven);
    assert(morning(seven, 0) == eight && morning(eight + 30, 0) == eight);
    assert(morning(eight, day(eight)) == stamp(12, 20, 8));
    assert(morning(eight + 60, 0) == stamp(12, 20, 8));
    assert(day(morning(stamp(12, 31, 20), 0)) == 20270101);
    for (int month : {3, 10}) {
        const int sunday = month == 3 ? 29 : 25;
        const auto start = stamp(month, sunday - 1, 23);
        const auto end = stamp(month, sunday, 7);
        assert(afterQuiet(start) == end && morning(start, 0) == end + 3600);
        assert(end - start == (month == 3 ? 7 : 9) * 3600);
    }

    assert(!surprise({}, 0, 0) && !surprise({17}, 17, 1));
    assert(surprise({17}, 0, 12) == 17);
    std::vector<uint32_t> ids{1, 3, 27, 44, 500, 3002, 0xfffffffeu};
    for (auto current : ids) {
        std::set<uint32_t> seen;
        for (unsigned i = 0; i < ids.size() - 1; ++i) seen.insert(surprise(ids, current, i));
        assert(!seen.count(current) && seen.size() == ids.size() - 1);
    }
    Round round;
    assert(!round.next({}, 0, 1) && !round.next({1}, 1, 1));
    assert(round.next({5}, 1, 1) == 5);
    for (; ids.size() >= 2; ids.pop_back()) {
        round = {};
        auto current = ids.front();
        for (unsigned cycle = 0; cycle < 100; ++cycle) {
            std::set<uint32_t> seen;
            for (size_t i = 0; i < ids.size(); ++i) {
                auto restored = round; // As after sleep. Only commit after a successful display.
                const auto next = restored.next(ids, current, cycle * 413u);
                assert(next && next != current && seen.insert(next).second);
                round = restored;
                current = next;
            }
            assert(seen == std::set<uint32_t>(ids.begin(), ids.end()));
        }
    }
}
