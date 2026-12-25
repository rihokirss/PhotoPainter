#include "frame.h"
#include "portal.h"
#include "key_transport.h"
#include <DNSServer.h>
#include <sodium.h>

namespace {
constexpr uint32_t lifetime = 300000;
constexpr uint32_t confirmation = 30000;
constexpr uint32_t joinBudget = 35000;
} // namespace

// Synchronous like a voice job. The normal portal is stopped BEFORE
// enabling an open radio and is never restarted while that radio is on.
void Frame::setupWifi() {
    if (!stopPortal()) return finish("Veebiserverit ei saanud peatada");
    setLights(indicators::Mode::Setup);
    leaveNetwork();
    publishNetworks("{}");
    setupState("scanning", false);
    // Build the first public list in STA mode, before the phone needs DNS.
    scanWifi(true);
    char name[24];
    snprintf(name, sizeof(name), "PhotoPainter-%04X", unsigned(ESP.getEfuseMac() >> 32) & 0xffff);
    DNSServer dns;
    const auto started = millis();
    const bool running =
        WiFi.mode(WIFI_AP_STA) && WiFi.softAP(name, nullptr, 1, false, 1) && startPortal(gallery, true);
    bool connected = false;
    WifiProfile pending;
    bool waiting = false, released = false;
    uint32_t proposed = 0;
    if (running) {
        dns.setTTL(0);
        dns.start(53, "*", WiFi.softAPIP());
        setupState("idle", true);
    }
    while (running && millis() - started < lifetime) {
        dns.processNextRequest();
        const uint32_t now = millis();
        setLights(waiting ? indicators::Mode::Confirm : indicators::Mode::Setup);
        if (!digitalRead(bootPin)) {
            delay(35);
            if (!digitalRead(bootPin)) break;
        }
        Job job{};
        if (!waiting && takeJob(job)) {
            if (now - started >= lifetime - joinBudget) {
                freeJobPayload(job);
                setupState("expired", false);
            } else if (job.action == Action::ScanWifi) {
                setupState("scanning", false);
                scanWifi(true);
                setupState("idle", true);
            } else {
                const bool valid = job.action == Action::Wifi &&
                                   pending.parse(reinterpret_cast<const char *>(job.payload), job.size);
                freeJobPayload(job);
                if (!valid || (networks.count == WifiProfiles::limit && networks.find(pending.ssid) < 0)) {
                    sodium_memzero(&pending, sizeof(pending));
                    setupState(valid ? "full" : "failed", true);
                } else {
                    waiting = true;
                    released = false;
                    proposed = now;
                    setupState("confirm", false);
                }
            }
        }
        if (waiting) {
            if (now - proposed >= confirmation || now - started >= lifetime - joinBudget) {
                waiting = false;
                sodium_memzero(&pending, sizeof(pending));
                setupState("expired", true);
            } else if (digitalRead(keyPin)) {
                released = true;
            } else if (released) {
                delay(35);
                if (digitalRead(keyPin)) continue;
                setLights(indicators::Mode::Setup);
                setupState("joining", false);
                dns.stop();
                connected = tryNetwork(pending, true);
                sodium_memzero(&pending, sizeof(pending));
                if (connected) {
                    setupState("done", false);
                    delay(2000);
                    break;
                }
                waiting = false;
                dns.start(53, "*", WiFi.softAPIP());
                setupState("failed", true);
            }
        }
        delay(10);
    }
    sodium_memzero(&pending, sizeof(pending));
    setupState("closed", false);
    dns.stop();
    // Fail closed on any mode transition failure. A reset starts in STA only.
    if (!WiFi.mode(WIFI_STA) || WiFi.getMode() != WIFI_STA || !stopPortal()) {
        ESP.restart();
        return;
    }
    Job leftover{};
    while (takeJob(leftover))
        freeJobPayload(leftover);
    publishNetworks("{}");
    setLights(indicators::Mode::Off);
    if (!connected) {
        triedNetworks = 0;
        chooseNetwork();
    }
    WiFi.setAutoReconnect(true);
    wakeHeld = !digitalRead(keyPin);
    while (!digitalRead(bootPin))
        delay(20);
    if (!startPortal(gallery)) return finish("Veebiserveri viga");
    finish(running ? nullptr : "Seadistusvõrgu avamine ebaõnnestus");
}
