#include "frame.h"
#include "portal.h"
#include "key_transport.h"
#include <ESPmDNS.h>
#include <sodium.h>

namespace {
void scanDone() {
    const auto start = millis();
    while (WiFi.scanComplete() == WIFI_SCAN_RUNNING && millis() - start < 6000)
        delay(25);
    WiFi.scanDelete();
}

bool waitForNetwork(const char *ssid) {
    const auto start = millis();
    while (millis() - start < 20000) {
        if (WiFi.isConnected() && WiFi.SSID() == ssid && uint32_t(WiFi.localIP())) return true;
        delay(100);
    }
    return false;
}
} // namespace

void Frame::connectWifi() {
    apiKey = prefs.getString("token", "");
    if (prefs.isKey("profiles")) {
        if (prefs.getBytesLength("profiles") != sizeof(networks) ||
            prefs.getBytes("profiles", &networks, sizeof(networks)) != sizeof(networks) || !networks.valid())
            networks = {};
    } else {
        // Read old installations without rewriting flash until the first edit.
        WifiProfile previous;
        if (prefs.getBytesLength("network") != sizeof(previous) ||
            prefs.getBytes("network", &previous, sizeof(previous)) != sizeof(previous) || previous.ssid[32] ||
            previous.password[63] || !previous.ssid[0]) {
            prefs.getString("ssid", "").toCharArray(previous.ssid, sizeof(previous.ssid));
            prefs.getString("password", "").toCharArray(previous.password, sizeof(previous.password));
        }
        if (previous.ssid[0]) networks.remember(previous);
        sodium_memzero(&previous, sizeof(previous));
    }
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    WiFi.setHostname("photopainter");
    WiFi.setAutoReconnect(true);
    WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
    WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
    chooseNetwork();
    configTzTime("EET-2EEST,M3.5.0/3,M10.5.0/4", "pool.ntp.org", "time.google.com");
}

void Frame::chooseNetwork() {
    if (!networks.count) {
        roaming.reset();
        joiningNetwork = -1;
        return;
    }
    if (triedNetworks == (1u << networks.count) - 1) triedNetworks = 0;
    joiningNetwork = roaming.beginSaved(networks, triedNetworks);
}

void Frame::recoverWifi() {
    if (!networks.count) return;
    if (networks.count == 1 && joiningNetwork == 0) return roaming.recover(networks.entries[0].password);
    if (joiningNetwork >= 0) triedNetworks |= 1u << joiningNetwork;
    leaveNetwork();
    chooseNetwork();
    WiFi.setAutoReconnect(true);
}

void Frame::leaveNetwork() {
    if (online) MDNS.end();
    online = false;
    advertisedIP = 0;
    WiFi.setAutoReconnect(false);
    WiFi.disconnect();
    scanDone();
    roaming.reset();
    const auto start = millis();
    while (WiFi.isConnected() && millis() - start < 3000)
        delay(25);
}

bool Frame::saveNetworks(const WifiProfiles &next) {
    if (!next.valid() || prefs.putBytes("profiles", &next, sizeof(next)) != sizeof(next)) return false;
    networks = next;
    triedNetworks = 0;
    joiningNetwork = networks.find(WiFi.SSID().c_str());
    for (const char *name : {"network", "ssid", "password"})
        if (prefs.isKey(name)) prefs.remove(name);
    return true;
}

bool Frame::tryNetwork(const WifiProfile &next, bool setup) {
    WifiProfiles updated = networks;
    bool ok = updated.remember(next);
    if (ok) {
        leaveNetwork();
        roaming.begin(next.ssid, next.password);
        ok = waitForNetwork(next.ssid) && saveNetworks(updated);
        if (!ok) {
            leaveNetwork();
            if (!setup) chooseNetwork();
        }
        if (!setup) WiFi.setAutoReconnect(true);
    }
    sodium_memzero(&updated, sizeof(updated));
    return ok;
}

void Frame::changeWifi(Job job) {
    WifiProfile next;
    if (job.action == Action::Wifi) {
        const bool valid = next.parse(reinterpret_cast<const char *>(job.payload), job.size);
        freeJobPayload(job);
        if (!valid) return finish("Kontrolli võrgu nime ja parooli");
    } else {
        const int index = networks.find(reinterpret_cast<const char *>(job.payload));
        freeJobPayload(job);
        if (index < 0) return finish("Salvestatud võrku ei leitud");
        if (job.action == Action::ForgetWifi) {
            WifiProfiles updated = networks;
            const bool ok = updated.forget(networks.entries[index].ssid) && saveNetworks(updated);
            sodium_memzero(&updated, sizeof(updated));
            if (ok && joiningNetwork < 0) {
                // Leave the current LAN reachable until the next disconnect.
                WiFi.setAutoReconnect(false);
                roaming.reset();
            }
            return finish(ok ? nullptr : "Võrgu eemaldamine ebaõnnestus");
        }
        next = networks.entries[index];
    }
    if (networks.count == WifiProfiles::limit && networks.find(next.ssid) < 0) {
        sodium_memzero(&next, sizeof(next));
        return finish("Kümme võrku on juba salvestatud. Eemalda esmalt üks võrk.");
    }
    setState("Proovin uut Wi-Fi ühendust");
    delay(750);
    const bool ok = tryNetwork(next, false);
    sodium_memzero(&next, sizeof(next));
    finish(ok ? nullptr : "Uue võrguga ei saanud ühendust. Varasemad võrgud jäid alles.");
}

void Frame::scanWifi(bool setup) {
    static uint32_t revision = 0;
    // The Arduino Wi-Fi event handler owns the driver's scan results.
    // Wait for that handler in both modes, just as we do on initial join.
    scanDone();
    int count = WiFi.scanNetworks(false, false, false, 220);
    if (setup && count < 0) {
        // Allow a pending STA disconnect to finish before retrying.
        delay(300);
        scanDone();
        count = WiFi.scanNetworks(false, false, false, 220);
    }
    DynamicJsonDocument list(16384);
    list["revision"] = ++revision;
    list["failed"] = count < 0;
    auto saved = list.createNestedArray("saved");
    if (!setup)
        for (unsigned i = 0; i < networks.count; ++i)
            saved.add(String(networks.entries[i].ssid));
    auto aps = list.createNestedArray("aps");
    for (int i = 0; i < count && i < 64; ++i) {
        const auto name = WiFi.SSID(i);
        if (name.isEmpty() || name.indexOf('\n') >= 0 || name.indexOf('\r') >= 0) continue;
        auto ap = aps.createNestedObject();
        ap["name"] = name;
        ap["rssi"] = WiFi.RSSI(i);
        ap["channel"] = WiFi.channel(i);
        ap["ap"] = WiFi.BSSIDstr(i).substring(12);
        const auto mode = WiFi.encryptionType(i);
        ap["supported"] = mode == WIFI_AUTH_WPA2_PSK || mode == WIFI_AUTH_WPA_WPA2_PSK ||
                          mode == WIFI_AUTH_WPA3_PSK || mode == WIFI_AUTH_WPA2_WPA3_PSK;
    }
    WiFi.scanDelete();
    String json;
    serializeJson(list, json);
    publishNetworks(json);
}
