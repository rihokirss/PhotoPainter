#include "roaming.h"
#include <cassert>
#include <cstdio>

int main() {
    Roaming ap;
    std::atomic<bool> busy{false};
    auto go = [] { return false; };
    clockMs = UINT32_MAX - 10000;
    WiFi.found = {{-68, {1}}, {-40, {2}, "other"}, {-50, {3}, "home", 0}};
    ap.begin("home", "dummy");
    assert(WiFi.current[0] == 1 && !ap.needsVoiceCheck());
    WiFi.found.push_back({-62, {4}});
    for (int i = 1; i < 6; ++i) {
        delay(5000);
        ap.poll(true, busy);
    }
    assert(WiFi.scans == 1 && !ap.needsVoiceCheck());
    delay(5000);
    ap.poll(true, busy);
    assert(WiFi.scans == 2 && ap.needsVoiceCheck());
    // KEY can reuse an unfinished idle scan, even across millis() wrap.
    assert(ap.beforeVoice(go) == Roaming::Check::Ready);
    assert(WiFi.scans == 2 && WiFi.current[0] == 4 && !ap.needsVoiceCheck());

    delay(30000);
    WiFi.level = -67;
    assert(!ap.needsVoiceCheck());
    WiFi.level = -68;
    WiFi.found = {{-63, {1}}};
    assert(ap.needsVoiceCheck() && ap.beforeVoice(go) == Roaming::Check::Ready);
    assert(WiFi.current[0] == 4 && WiFi.joins == 2);
    // A cached result becomes usable when the current signal drops.
    WiFi.level = -69;
    assert(ap.needsVoiceCheck() && ap.beforeVoice(go) == Roaming::Check::Ready);
    assert(WiFi.current[0] == 1 && WiFi.scans == 3);

    delay(30000);
    WiFi.found = {{-52, {5}}};
    assert(ap.beforeVoice([] { return true; }) == Roaming::Check::Cancelled);
    delay(120);
    busy = true;
    ap.poll(true, busy);
    assert(busy && WiFi.current[0] == 1);
    busy = false;
    WiFi.failJoin = true;
    assert(ap.beforeVoice(go) == Roaming::Check::Ready);
    assert(WiFi.recoveries == 1 && !ap.needsVoiceCheck());

    WiFi.failJoin = false;
    delay(30000);
    ap.poll(false, busy);
    for (int i = 0; i < 3; ++i) {
        delay(5000);
        ap.poll(true, busy);
        assert(WiFi.scans == (i == 2 ? 5u : 4u));
    }
    delay(120);
    ap.poll(true, busy);
    assert(!busy && WiFi.current[0] == 5);
    // A move should override the recent boot scan, including on an early KEY.
    WiFi.level = -65;
    WiFi.found = {{-71, {1}}, {-65, {2}}, {-20, {3}, "other"}};
    ap.begin("home", "dummy");
    assert(WiFi.current[0] == 2);
    unsigned scans = WiFi.scans;
    WiFi.level = -75;
    assert(!ap.needsVoiceCheck());
    WiFi.level = -76;
    WiFi.found = {{-76, {2}}, {-71, {1}}};
    assert(ap.needsVoiceCheck() && ap.beforeVoice(go) == Roaming::Check::Ready);
    ++scans;
    assert(WiFi.scans == scans && WiFi.current[0] == 2); // 5 dB is not enough.
    for (int level : {-76, -74, -76, -73, -76}) {
        WiFi.level = level;
        delay(1000);
        ap.poll(true, busy);
        assert(WiFi.scans == scans && !ap.needsVoiceCheck());
    }

    // A sudden fall is also actionable when the resulting signal exceeds -68.
    WiFi.level = -51;
    delay(1000);
    ap.poll(true, busy);
    WiFi.level = -63;
    WiFi.found = {{-63, {2}}, {-56, {1}}};
    delay(1000);
    ap.poll(true, busy, false);
    ++scans;
    assert(WiFi.scans == scans && ap.needsVoiceCheck());
    assert(ap.beforeVoice(go) == Roaming::Check::Ready);
    assert(WiFi.current[0] == 1 && WiFi.scans == scans);

    // Check once after a transport failure, even with good RSSI. Busy jobs
    // and held buttons postpone the scan, and the next KEY reuses it.
    WiFi.level = -56;
    WiFi.found = {{-56, {1}}, {-49, {4}}};
    ap.connectionFailed();
    busy = true;
    ap.poll(true, busy);
    busy = false;
    ap.poll(false, busy);
    assert(WiFi.scans == scans && ap.needsVoiceCheck());
    ap.poll(true, busy, false);
    ++scans;
    assert(WiFi.scans == scans);
    delay(120);
    ap.poll(true, busy, false);
    assert(WiFi.current[0] == 4 && !ap.needsVoiceCheck());
    ap.poll(true, busy);
    assert(WiFi.scans == scans);

    // Moving while busy does not trigger a scan or an AP switch mid-job.
    busy = true;
    WiFi.level = -81;
    WiFi.found = {{-81, {4}}, {-62, {6}}};
    delay(1000);
    ap.poll(true, busy);
    assert(WiFi.scans == scans && WiFi.current[0] == 4);
    busy = false;
    ap.poll(true, busy);
    ++scans;
    assert(WiFi.scans == scans);
    delay(120);
    ap.poll(true, busy);
    assert(WiFi.current[0] == 6);

    WifiProfiles saved;
    assert(ap.beginSaved(saved) < 0);
    assert(saved.remember({"cabin", "example1"}));
    assert(saved.remember({"home", "example2"}));
    WiFi.found = {{-70, {1}}, {-49, {2}, "cabin"}, {-44, {3}, "other"}, {-56, {4}, "cabin"}};
    assert(ap.beginSaved(saved) == 1 && WiFi.current[0] == 2);
    assert(ap.beginSaved(saved, 2) == 0 && WiFi.current[0] == 1);
    WiFi.found.clear();
    assert(ap.beginSaved(saved) == 0 && ap.beginSaved(saved, 1) == 1);
    assert(saved.remember({"cabin", "updated!"}));
    assert(saved.count == 2 && !strcmp(saved.entries[0].password, "updated!"));
    assert(saved.forget("home") && !saved.forget("home"));
    for (unsigned i = 1; i < WifiProfiles::limit; ++i) {
        WifiProfile profile{"hotel", "example3"};
        profile.ssid[5] = char('0' + i);
        assert(saved.remember(profile));
    }
    assert(!saved.remember({"additional", "example4"}) && saved.valid());
    assert(saved.remember({"cabin", "example5"}) && saved.count == 10);
    assert(saved.forget("hotel5") && saved.valid() && !saved.entries[9].password[0]);
    saved.entries[0].ssid[32] = 'x';
    assert(!saved.valid());
    saved.count = 11;
    assert(!saved.valid());
    puts("Roaming thresholds, sudden drops, failure recovery, busy gate and scan reuse passed");
}
