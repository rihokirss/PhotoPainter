#pragma once
#include <atomic>
#include <WiFi.h>
#include "wifi_profile.h"

// Only compare APs for our configured SSID. Copy before freeing scan results.
// BSSID selection applies to this association only, never to saved credentials.
class Roaming {
    struct Choice {
        int level = -127, channel = 0;
        uint8_t mac[6]{};
    };
    static constexpr int weakDbm = -68;
    static constexpr int criticalDbm = -75;
    static constexpr int dropDb = 12;
    static constexpr int improvementDb = 6;
    static constexpr uint32_t intervalMs = 30000;
    Choice candidate;
    String ssid;
    uint32_t checked = 0, sampled = 0, scanned = 0;
    int previous = 0;
    bool critical = false, urgent = false, fastScan = false;
    unsigned weak = 0;
    bool scanning = false, haveScan = false;

    bool due(uint32_t now) const { return !haveScan || now - scanned >= intervalMs; }

    // A weak room is one event, not a reason to scan on every poll.
    // Re-arm the threshold only after reception has recovered by 6 dB.
    void observe(int level) {
        if (level >= 0 || level <= -127) return;
        if ((level < criticalDbm && !critical) || (previous && previous - level >= dropDb)) urgent = true;
        if (level < criticalDbm) critical = true;
        if (level >= criticalDbm + improvementDb) critical = false;
        previous = level;
    }

    bool better() const {
        const int current = WiFi.RSSI();
        const auto here = WiFi.BSSID();
        return candidate.channel && here && (current <= weakDbm || fastScan) &&
               candidate.level >= current + improvementDb && memcmp(here, candidate.mac, 6) != 0;
    }

    void startScan() {
        weak = 0;
        scanned = millis();
        haveScan = true;
        fastScan = urgent;
        urgent = false;
        candidate = Choice{};
        scanning = WiFi.scanNetworks(true, false, false, 220, 0, ssid.c_str()) == WIFI_SCAN_RUNNING;
    }

    bool scanFinished() {
        const int count = WiFi.scanComplete();
        if (count == WIFI_SCAN_RUNNING) return false;
        candidate = strongest(count);
        scanning = false;
        return true;
    }

    Choice strongest(int count) {
        Choice best;
        for (int i = 0; i < count && i < 256; ++i) {
            const int level = WiFi.RSSI(i);
            if (level <= best.level || level >= 0 || !WiFi.BSSID(i) || WiFi.SSID(i) != ssid ||
                WiFi.encryptionType(i) < WIFI_AUTH_WPA2_PSK)
                continue;
            best.level = level;
            best.channel = WiFi.channel(i);
            memcpy(best.mac, WiFi.BSSID(i), sizeof(best.mac));
        }
        WiFi.scanDelete();
        return best;
    }

    void join(const Choice &ap, const String &password) {
        previous = ap.channel ? ap.level : 0;
        critical = previous < criticalDbm;
        if (ap.channel) {
            Serial.printf("Wi-Fi: selected AP ...%02X:%02X on %d, %d dBm\n", ap.mac[4], ap.mac[5], ap.channel,
                          ap.level);
            WiFi.begin(ssid.c_str(), password.c_str(), ap.channel, ap.mac);
        } else {
            WiFi.begin(ssid.c_str(), password.c_str());
        }
    }

  public:
    void begin(const String &network, const String &password) {
        scanning = urgent = fastScan = false;
        checked = sampled = millis();
        weak = 0;
        ssid = network;
        scanned = millis();
        haveScan = true;
        candidate = strongest(WiFi.scanNetworks(false, false, false, 220, 0, ssid.c_str()));
        join(candidate, password);
    }

    // One radio scan covers all saved SSIDs. Rotate past profiles that
    // failed to associate, even if they have the strongest signal.
    int beginSaved(const WifiProfiles &profiles, unsigned skipped = 0) {
        if (!profiles.count) return -1;
        if (skipped == (1u << profiles.count) - 1) skipped = 0;
        int selected = -1;
        int best = -127;
        const int count = WiFi.scanNetworks(false, false, false, 220);
        for (int i = 0; i < count && i < 256; ++i) {
            const int index = profiles.find(WiFi.SSID(i).c_str());
            const int level = WiFi.RSSI(i);
            if (index < 0 || (skipped & (1u << index)) || level <= best || level >= 0 ||
                WiFi.encryptionType(i) < WIFI_AUTH_WPA2_PSK)
                continue;
            best = level;
            selected = index;
        }
        if (selected < 0) {
            selected = 0;
            while (skipped & (1u << selected))
                ++selected;
        }
        const auto &profile = profiles.entries[selected];
        scanning = urgent = fastScan = false;
        checked = sampled = scanned = millis();
        haveScan = true;
        weak = 0;
        ssid = profile.ssid;
        candidate = strongest(count);
        join(candidate, profile.password);
        return selected;
    }

    void reset() {
        scanning = urgent = fastScan = haveScan = critical = false;
        previous = weak = 0;
        candidate = Choice{};
        ssid = "";
    }

    void recover(const String &password) {
        // The last AP may have disappeared. Release the BSSID restriction.
        candidate = Choice{};
        if (!ssid.isEmpty()) join(Choice{}, password);
    }

    // Called after the transport has closed. Never restart a paid session.
    void connectionFailed() { urgent = true; }

    bool needsVoiceCheck() {
        if (scanning) return true;
        if (ssid.isEmpty() || !WiFi.isConnected()) return false;
        const int level = WiFi.RSSI();
        observe(level);
        return urgent || (level <= weakDbm && due(millis())) || (!due(millis()) && better());
    }

    // Frame already owns busy. Never start TLS while still changing BSSID.
    // Reuse a running background scan or its recent result. A second KEY
    // press cancels the voice request even if Wi-Fi is still reconnecting.
    enum class Check { Ready, Cancelled, Offline };
    template <class Cancelled> Check beforeVoice(Cancelled cancelled) {
        if (!scanning && !ssid.isEmpty() && WiFi.isConnected()) {
            const int level = WiFi.RSSI();
            observe(level);
            if (urgent || (level <= weakDbm && due(millis()))) startScan();
        }
        while (scanning && !scanFinished()) {
            if (cancelled()) return Check::Cancelled;
            delay(20);
        }
        if (cancelled()) return Check::Cancelled;
        if (!WiFi.isConnected()) return Check::Offline;
        if (!better()) return Check::Ready;

        const String password = WiFi.psk();
        join(candidate, password);
        for (int attempt = 0; attempt < 2; ++attempt) {
            const uint32_t start = millis();
            while (millis() - start < 5000) {
                if (cancelled()) return Check::Cancelled;
                const auto here = WiFi.BSSID();
                if (WiFi.isConnected() && here && WiFi.SSID() == ssid && uint32_t(WiFi.localIP()) &&
                    (attempt || memcmp(here, candidate.mac, 6) == 0))
                    return Check::Ready;
                delay(40);
            }
            if (!attempt) {
                candidate = Choice{};
                recover(password);
            }
        }
        return Check::Offline;
    }

    void poll(bool idle, std::atomic<bool> &busy, bool routine = true) {
        const uint32_t now = millis();
        if (scanning) {
            if (!scanFinished()) return;
            if (idle && WiFi.isConnected() && better() && !busy.exchange(true)) {
                join(candidate, WiFi.psk());
                busy = false;
            }
            return;
        }
        if (!idle || busy || ssid.isEmpty() || !WiFi.isConnected()) {
            weak = 0;
            return;
        }
        if (!urgent && now - sampled < 1000) return;
        sampled = now;
        const int level = WiFi.RSSI();
        observe(level);
        if (urgent) {
            startScan();
            return;
        }
        if (now - checked < 5000) return;
        checked = now;
        if (!routine || level > weakDbm) {
            weak = 0;
            return;
        }
        if (++weak >= 3 && due(now)) startScan();
    }
};
