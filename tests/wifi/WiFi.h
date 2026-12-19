#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

struct String : std::string {
    using std::string::string;
    bool isEmpty() const { return empty(); }
};

static uint32_t clockMs;
inline uint32_t millis() {
    return clockMs;
}
inline void delay(uint32_t ms) {
    clockMs += ms;
}
static struct {
    void printf(const char *, ...) {}
} Serial;

constexpr int WIFI_SCAN_RUNNING = -1, WIFI_AUTH_WPA2_PSK = 3;
struct AccessPoint {
    int level;
    uint8_t mac[6];
    String name = "home";
    int security = WIFI_AUTH_WPA2_PSK;
};

static struct {
    std::vector<AccessPoint> found;
    uint8_t current[6]{};
    unsigned scans = 0, joins = 0, recoveries = 0;
    int level = -68;
    bool online = true, failJoin = false;
    uint32_t scanTime = 0;

    int scanNetworks(bool async, bool, bool, int, int = 0, const char * = nullptr) {
        ++scans;
        scanTime = millis();
        return async ? WIFI_SCAN_RUNNING : int(found.size());
    }
    int scanComplete() { return millis() - scanTime < 100 ? WIFI_SCAN_RUNNING : int(found.size()); }
    void scanDelete() {}
    int RSSI() const { return level; }
    int RSSI(int i) const { return found.at(i).level; }
    const uint8_t *BSSID() const { return online ? current : nullptr; }
    const uint8_t *BSSID(int i) const { return found.at(i).mac; }
    String SSID() const { return "home"; }
    String SSID(int i) const { return found.at(i).name; }
    String psk() const { return "dummy"; }
    int encryptionType(int i) const { return found.at(i).security; }
    int channel(int i) const { return 1 + i; }
    bool isConnected() const { return online; }
    int localIP() const { return online ? 1 : 0; }
    void begin(const char *, const char *, int, const uint8_t *mac) {
        ++joins;
        online = !failJoin;
        if (online) memcpy(current, mac, 6);
    }
    void begin(const char *, const char *) {
        ++recoveries;
        online = true;
    }
} WiFi;
