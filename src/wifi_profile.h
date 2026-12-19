#pragma once
#include <stddef.h>
#include <string.h>

// The browser posts UTF-8 "name\npassphrase". Keep both in one NVS record
// so a power cut cannot pair a new SSID with an old password.
struct WifiProfile {
    char ssid[33]{};
    char password[64]{};

    bool parse(const char *data, size_t size) {
        if (!data || size < 10 || size > 96 || memchr(data, 0, size) || memchr(data, '\r', size))
            return false;
        const auto sep = static_cast<const char *>(memchr(data, '\n', size));
        if (!sep || sep == data || sep - data > 32) return false;
        const size_t passLen = size - (sep - data) - 1;
        if (passLen < 8 || passLen > 63 || memchr(sep + 1, '\n', passLen)) return false;
        memcpy(ssid, data, sep - data);
        ssid[sep - data] = 0;
        memcpy(password, sep + 1, passLen);
        password[passLen] = 0;
        return true;
    }
};

// Store the whole set as one NVS blob. The last successful manual choice
// comes first and is also the fallback when the network is hidden.
struct WifiProfiles {
    static constexpr unsigned limit = 10;
    unsigned count = 0;
    WifiProfile entries[limit]{};

    int find(const char *ssid) const {
        for (unsigned i = 0; i < count; ++i)
            if (!strcmp(entries[i].ssid, ssid)) return int(i);
        return -1;
    }
    bool valid() const {
        if (count > limit) return false;
        for (unsigned i = 0; i < count; ++i) {
            const auto &p = entries[i];
            if (!p.ssid[0] || p.ssid[32] || p.password[63] || find(p.ssid) != int(i)) return false;
        }
        return true;
    }
    bool forget(const char *ssid) {
        const int index = find(ssid);
        if (index < 0) return false;
        for (unsigned i = index + 1; i < count; ++i)
            entries[i - 1] = entries[i];
        entries[--count] = {};
        return true;
    }
    bool remember(WifiProfile next) {
        forget(next.ssid);
        if (count == limit) return false;
        for (unsigned i = count; i; --i)
            entries[i] = entries[i - 1];
        entries[0] = next;
        ++count;
        return true;
    }
};
