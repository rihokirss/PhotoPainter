#include "frame.h"
#include "slideshow.h"
#include "portal.h"
#include <ESPmDNS.h>
#include "local_name.h"
#include "release.h"

namespace {
// Keep a pending photo deadline across an earlier update-only wake.
RTC_DATA_ATTR uint32_t panelDue = 0;
RTC_DATA_ATTR bool updateWake = false;
} // namespace

void Frame::printStatus() {
    printSupply();
    Serial.printf("ip=%s wifi=%d battery=%d usb=%d charge=%s temp=%.1f RH=%.1f SD=%d heap=%u PSRAM=%u time=%ld\n",
                  WiFi.localIP().toString().c_str(), WiFi.status(), readings.battery, readings.usb,
                  indicators::name(readings.charge), readings.temperature, readings.humidity,
                  gallery.hasCard(), ESP.getFreeHeap(), ESP.getFreePsram(), long(time(nullptr)));
}

void Frame::serialControl() {
    if (!Serial.available()) return;
    String line = Serial.readStringUntil('\n');
    if (line == "status") printStatus();
#ifdef PHOTOPAINTER_AUDIO_DIAGNOSTICS
    if ((line == "speaker" || line == "duplex") && !busy.exchange(true)) {
        const bool duplex = line == "duplex";
        if (audioBegin(duplex)) {
            if (duplex)
                testDuplex();
            else
                testSpeaker();
            audioEnd();
            Serial.printf("Audio done heap=%u\n", ESP.getFreeHeap());
        }
        busy = false;
    }
#endif
    if (line.startsWith("setup ")) {
        StaticJsonDocument<768> doc;
        if (deserializeJson(doc, line.c_str() + 6)) return;
        String ssid = doc["ssid"] | "";
        String password = doc["password"] | "";
        String token = doc["token"] | "";
        if (!ssid.length() || ssid.length() > 32 || password.length() > 63 || !token.startsWith("sk-") ||
            token.length() > 300 || token.indexOf('\r') >= 0 || token.indexOf('\n') >= 0)
            return;
        if (prefs.putString("ssid", ssid) && prefs.putString("password", password) &&
            prefs.putString("token", token)) {
            if (prefs.isKey("profiles")) prefs.remove("profiles");
            if (prefs.isKey("network")) prefs.remove("network");
            Serial.println("Configured");
            delay(150);
            ESP.restart();
        }
    }
}

bool Frame::clockReady() {
    return time(nullptr) >= 1700000000;
}

void Frame::updateStatus() {
    DynamicJsonDocument status(4864);
    status["state"] = state;
    status["wake"] = boardWakeReason();
    status["busy"] = busy.load();
    status["error"] = failed;
    status["quietLights"] = quietLights;
    status["id"] = gallery.selected();
    status["firmware"] = release::identity;
    status["lastCheck"] = lastCheck;
    status["updateResult"] = updateResult;
    status["localName"] = localName;
    status["mdns"] = bool(advertisedIP);
    status["wide"] = gallery.isWide();
    status["ditherTest"] = gallery.comparisonMode() != DitherMode::Photo;
    status["hybridTest"] = gallery.comparisonMode() == DitherMode::Hybrid;
    status["slideMinutes"] = slides.minutes;
    status["slideFavorites"] = slides.favorites;
    status["dailyPhoto"] = slides.daily;
    status["quietHours"] = slides.quiet;
    status["slidesPaused"] = slides.enabled() && !gallery.canSlide(slides.favorites);
    const auto room = gallery.climate();
    status["roomMode"] = int(roomAuto);
    status["powerSaver"] = powerSaver;
    status["roomPhoto"] = room.valid == roomWithPhoto;
    status["roomRevision"] = gallery.climateRevision();
    status["roomAt"] = room.date;
    status["flip"] = gallery.flipped;
    const auto tone = gallery.tone();
    status["processing"] = bool(tone.processing);
    status["brightness"] = int(tone.brightness);
    status["contrast"] = int(tone.contrast);
    status["saturation"] = int(tone.saturation);
    status["sd"] = gallery.hasCard();
    status["battery"] = readings.battery;
    status["usb"] = readings.usb;
    status["charge"] = indicators::name(readings.charge);
    status["nearFull"] = chargeDisplay.nearFull && readings.charge == indicators::Charge::Charging;
    status["batteryMv"] = readings.batteryMv;
    status["chargePhase"] = readings.phase;
    if (readings.termination >= 0) status["terminationEnabled"] = bool(readings.termination & 0x10);
    status["terminationMa"] = indicators::terminationMa(readings.termination);
    status["lastFull"] = chargeDisplay.lastFull;
    status["temperature"] = readings.temperature;
    status["humidity"] = readings.humidity;
    status["rssi"] = WiFi.RSSI();
    if (WiFi.isConnected()) {
        status["ssid"] = WiFi.SSID();
        status["ap"] = WiFi.BSSIDstr().substring(12);
        status["channel"] = WiFi.channel();
    }
    status["seconds"] = lastSeconds;
    status["audioGaps"] = audioGaps;
    status["gapRxMs"] = gapRxMs;
    status["gapDspUs"] = gapDspUs;
    status["maxDspUs"] = maxDspUs;
    status["queueMs"] = queueMs;
    status["duplexMs"] = duplexMs;
    status["autoDescribe"] = autoDescribe;
    status["revision"] = gallery.revision();
    status["trashCount"] = gallery.trashCount();
    status["live"] = startedLive != 0;
    if (lastStart.local) {
        auto timing = status.createNestedObject("voiceStartMs");
        timing["keyWait"] = lastStart.keyWait;
        timing["wifi"] = lastStart.wifi;
        timing["context"] = lastStart.context;
        timing["local"] = lastStart.local;
        timing["greeting"] = lastStart.greeting;
        timing["cue"] = lastStart.cue;
        timing["connected"] = lastStart.connected;
        timing["ready"] = lastStart.ready;
        timing["firstPacket"] = lastStart.firstPacket;
        timing["speech"] = lastStart.speech;
    }
    status["timeReady"] = clockReady();
    status["keySet"] = !apiKey.isEmpty();
    status["keyResult"] = keyResult;
    status["keyError"] = keyError;
    status["keyRevision"] = keyRevision;
    status["aiReady"] = !apiKey.isEmpty() && clockReady() && gallery.writable();
    status["climate"] = bool(gallery.climate().valid);
    status["count"] = gallery.list(status.createNestedArray("photos"));
    if (micReport.blocks) {
        auto mic = status.createNestedObject("mic");
        mic["blocks"] = micReport.blocks;
        mic["dsp"] = micReport.dsp;
        mic["corr"] = micReport.correlation;
        copyArray(micReport.quiet, mic.createNestedArray("p10"));
        copyArray(micReport.loud, mic.createNestedArray("p90"));
        copyArray(micReport.peak, mic.createNestedArray("peak"));
        copyArray(micReport.clipped, mic.createNestedArray("clip"));
        copyArray(micReport.gain, mic.createNestedArray("pga"));
    }
    String json;
    serializeJson(status, json);
    publishStatus(json);
}

void Frame::samplePower(bool sensors) {
    if (sensors)
        readings = measure();
    else
        readPower(readings);
    const bool paused = slideshow::powerSaver(powerSaver, readings.usb, readings.battery);
    if (powerSaver && !paused) {
        // Resume from the current time without replaying missed refreshes.
        scheduleStart = millis();
        dailyDue = 0;
    }
    powerSaver = paused;
    if (chargeDisplay.sample(readings.charge, readings.battery, millis(), clockReady() ? time(nullptr) : 0))
        prefs.putUInt("lastFull", chargeDisplay.lastFull);
}

void Frame::idleLights() {
    const auto mode = indicators::idle(readings.charge, readings.battery, quietLights, blinkingError,
                                       millis() - errorSince, chargeDisplay.nearFull);
    blinkingError = mode == indicators::Mode::Error;
    setLights(mode);
}

void Frame::setState(const char *message, indicators::Mode mode) {
    using indicators::Mode;
    state = message;
    failed = blinkingError = mode == Mode::Error;
    if (failed) errorSince = millis();
    if (failed || !busy)
        idleLights();
    else
        setLights(quietLights && mode == Mode::Work ? Mode::Off : mode);
    Serial.println(message);
    updateStatus();
}

void Frame::finish(const char *error) {
    lastActivity = millis();
    samplePower();
    busy = false;
    setState(error ? error : "Valmis", error ? indicators::Mode::Error : indicators::Mode::Off);
}

void Frame::setup() {
    Serial.begin(115200);
    Serial.setTimeout(1500);
    delay(1000);
    boardBegin();
    prefs.begin("painter");
    quietLights = prefs.getBool("quietLights", false);
    lastCheck = prefs.getUInt("lastCheck", 0);
    chargeDisplay.lastFull = prefs.getUInt("lastFull", 0);
    chargeDisplay.confirmed = chargeDisplay.lastFull != 0;
    localName = prefs.getString("localName", "raam");
    if (!validLocalName(localName.c_str())) localName = "raam";
    samplePower(true);
    idleLights();
    lastSeconds = prefs.getUInt("duration", 0);
    autoDescribe = prefs.getBool("autoDescribe", false);
    gallery.begin(prefs);
    panel::begin();
    // A retired experimental setting must never opt users into full flashes.
    roomAuto = prefs.getUChar("roomMode", 0) == 1;
    setenv("TZ", "EET-2EEST,M3.5.0/3,M10.5.0/4", 1);
    tzset();
    slides = slideshow::Plan::decode(prefs.getUInt("slidePlan", prefs.getUInt("slideMin", 0)));
    if (prefs.getBytesLength("dailyRound") == sizeof(dailyRound))
        prefs.getBytes("dailyRound", &dailyRound, sizeof(dailyRound));
    scheduleStart = millis();
    const bool timer = esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_TIMER;
    // A wake scheduled before the battery dropped may be for either OTA or the panel.
    if (timer && powerSaver && readings.onBattery() && digitalRead(keyPin) && digitalRead(bootPin))
        sleepNow();
    const auto now = uint32_t(time(nullptr));
    const auto interval = intervalMinutes();
    if ((timer || !strcmp(boardWakeReason(), "USB")) && panelDue) {
        if (interval) {
            const uint32_t left = panelDue > now ? panelDue - now : 0;
            scheduleStart -= (interval * 60 - std::min(interval * 60, left)) * 1000;
        } else if (slides.daily && !gallery.climate().valid && clockReady()) {
            dailyDue = panelDue;
        }
    }
    // A timer wake can be early, solely for updates, or inside quiet hours.
    // Recheck the same deadline used by the awake loop before pulsing the panel.
    if (timer && !updateWake && panelDue && digitalRead(keyPin) && digitalRead(bootPin) &&
        (!slides.quiet || clockReady()) && (!slides.daily || interval || clockReady())) {
        const auto error = panelDelay() == 0 ? runScheduled() : nullptr;
        if (error) {
            state = error;
            failed = blinkingError = true;
            errorSince = millis();
        } else {
            samplePower(true);
            if (readings.onBattery() && digitalRead(keyPin) &&
                !(clockReady() && !release::untilCheck(time(nullptr), lastCheck) &&
                  release::powered(false, readings.battery)))
                sleepNow();
        }
    }
    idleLights();
    connectWifi();
    printStatus();
    if (!startPortal(gallery)) setState("Veebiserveri viga", indicators::Mode::Error);
    lastActivity = millis();
    updateStatus();
    const auto cause = esp_sleep_get_wakeup_cause();
    wakeHeld = cause == ESP_SLEEP_WAKEUP_EXT0 || cause == ESP_SLEEP_WAKEUP_EXT1;
}

uint32_t Frame::intervalMinutes() const {
    if (gallery.climate().valid) return roomAuto ? 10 : 0;
    return slides.minutes && gallery.canSlide(slides.favorites) ? slides.minutes : 0;
}

// Zero means due now. UINT32_MAX means no display wake should be armed.
uint32_t Frame::panelDelay() {
    if (powerSaver) return UINT32_MAX;
    const auto interval = intervalMinutes();
    const time_t now = time(nullptr);
    if (slides.quiet && !clockReady()) return UINT32_MAX;
    uint32_t delayMs;
    if (interval) {
        dailyDue = 0; // A climate interval suspends the morning photo.
        delayMs = slideshow::remaining(interval, scheduleStart, millis());
    } else {
        if (!slides.daily || !clockReady() || !gallery.canSlide(true)) {
            dailyDue = 0;
            return UINT32_MAX;
        }
        if (!dailyDue || slideshow::day(dailyDue) == dailyRound.date ||
            (dailyDue < now && slideshow::day(dailyDue) != slideshow::day(now)))
            dailyDue = slideshow::morning(now, dailyRound.date);
        delayMs = dailyDue > now ? uint32_t(dailyDue - now) * 1000 : 0;
    }
    if (slides.quiet) {
        const time_t target = now + delayMs / 1000;
        const time_t allowed = slideshow::afterQuiet(target);
        if (allowed != target) delayMs = uint32_t(allowed - now) * 1000;
    }
    return delayMs;
}

const char *Frame::runScheduled() {
    const bool climate = gallery.climate().valid;
    samplePower(climate);
    if (powerSaver) return nullptr;
    scheduleStart = millis();
    if (!quietLights) setLights(indicators::Mode::Work);
    if (climate) {
        if (!isfinite(readings.temperature) || !isfinite(readings.humidity) || !clockReady())
            return "Näitude uuendamiseks puudub kellaaeg või mõõtmine";
        const auto next = sampleRoom(readings.temperature, readings.humidity);
        if (gallery.showClimate(next)) return nullptr;
        roomAuto = false;
        prefs.putUChar("roomMode", 0);
        return "Näitude värskendus ebaõnnestus. Automaatika peatatud.";
    }
    auto round = dailyRound;
    const auto next = gallery.slide(slides.favorites, slides.daily ? &round : nullptr);
    const bool ok = next && gallery.show(next);
    scheduleStart = millis();
    if (ok && !slides.daily) return nullptr;
    if (ok) {
        round.date = slideshow::day(time(nullptr));
        dailyDue = 0;
        dailyRound = round;
        if (prefs.putBytes("dailyRound", &round, sizeof(round)) == sizeof(round)) return nullptr;
    }
    slides.minutes = 0;
    slides.daily = false;
    prefs.putUInt("slidePlan", slides.encode());
    return ok ? "Päeva pilt on raamil, kuid järjekorra salvestamine nurjus. Vahetus peatatud."
              : "Pildi vahetus ebaõnnestus. Slaidiesitus peatatud.";
}

void Frame::sleepNow() {
    setLights(indicators::Mode::Off);
    enableButtonWake();
    // Check after clearing stale PMIC events, before planning either wake timer.
    samplePower();
    const uint32_t now = time(nullptr);
    const auto wait = panelDelay();
    uint32_t delayMs = wait == UINT32_MAX ? 0 : std::max(1000u, wait);
    panelDue = delayMs ? now + (delayMs + 999) / 1000 : 0;
    updateWake = false;
    if ((networks.count || prefs.isKey("profiles") || prefs.isKey("network") || prefs.isKey("ssid")) &&
        release::powered(readings.usb, readings.battery)) {
        // With no clock or no reachable LAN, retry tomorrow, not on a tight wake loop.
        const uint32_t remaining = clockReady() ? release::untilCheck(now, lastCheck) : 0;
        const uint32_t checkMs = (remaining ? remaining : release::day) * 1000;
        if (!delayMs || checkMs < delayMs) {
            delayMs = checkMs;
            updateWake = true;
        }
    }
    if (readings.usb) {
        delayMs = 1000;
        updateWake = true;
    }
    if (delayMs) esp_sleep_enable_timer_wakeup(uint64_t(delayMs) * 1000);
    esp_deep_sleep_start();
}

// Delegate operations run on the mDNS task. In ESP-IDF 4.4, mdns_free()
// does not reset the delegated host list. Detach the alias before shutdown.
bool Frame::removeAlias() {
    advertisedIP = 0;
    if (advertisedName.isEmpty()) return true;
    const char *name = advertisedName.c_str();
    if (mdns_delegate_hostname_remove(name) != ESP_OK) return false;
    for (unsigned i = 0; i < 50; ++i) {
        delay(10);
        if (!mdns_hostname_exists(name)) {
            advertisedName = "";
            return true;
        }
    }
    return false;
}

void Frame::stopAdvertising() {
    if (!mdnsRunning || !removeAlias()) return;
    MDNS.end();
    mdnsRunning = false;
}

bool Frame::advertise() {
    const uint32_t address = WiFi.localIP();
    if (!address || !removeAlias()) return false;
    if (!mdnsRunning) {
        if (!MDNS.begin("photopainter")) return false;
        // Wait for the primary name and its service before querying aliases.
        if (!MDNS.addService("http", "tcp", 80)) {
            MDNS.end();
            return false;
        }
        mdnsRunning = true;
    }
    mdns_ip_addr_t ip{};
    ip.addr.type = ESP_IPADDR_TYPE_V4;
    ip.addr.u_addr.ip4.addr = address;
    if (mdns_delegate_hostname_add(localName.c_str(), &ip) != ESP_OK) return false;
    advertisedName = localName;
    for (unsigned i = 0; i < 50; ++i) {
        delay(10);
        if (mdns_hostname_exists(localName.c_str())) {
            advertisedIP = address;
            return true;
        }
    }
    return false;
}

void Frame::loop() {
    // Keep the short second-tap window free of blocking background work.
    // An incoming web job takes priority and cancels the pending gesture.
    if (keyButton.waiting() && !busy) {
        buttons();
        delay(5);
        return;
    }
    serialControl();
    static uint32_t lastSensors, lastPower, lastReconnect;
    const auto now = millis();
    if (!busy && blinkingError) idleLights();
    static uint32_t mdnsAttempt;
    if (WiFi.isConnected() != online ||
        (online && advertisedIP != uint32_t(WiFi.localIP()) && now - mdnsAttempt >= 10000)) {
        online = WiFi.isConnected();
        lastReconnect = now;
        if (online) {
            triedNetworks = 0;
            mdnsAttempt = now;
            advertise();
            printStatus();
        } else {
            stopAdvertising();
        }
        updateStatus();
    }
    if (!online && !busy && now - lastReconnect > 20000) {
        lastReconnect = now;
        recoverWifi();
    }
    static uint32_t checkedTrash;
    if (clockReady() && (!checkedTrash || now - checkedTrash >= 3600000) && !busy.exchange(true)) {
        checkedTrash = now;
        if (gallery.purgeExpired()) galleryChanged = true;
        busy = false;
    }
    if (galleryChanged.exchange(false)) updateStatus();
    if (now - lastSensors > 10000) {
        lastSensors = lastPower = now;
        samplePower(true);
        if (!busy) idleLights();
        updateStatus();
    } else if (!busy && now - lastPower >= 1000) {
        lastPower = now;
        const auto old = readings;
        const bool nearFull = chargeDisplay.nearFull;
        const auto lastFull = chargeDisplay.lastFull;
        samplePower();
        if (old.charge != readings.charge || old.usb != readings.usb || old.battery != readings.battery ||
            old.phase != readings.phase || nearFull != chargeDisplay.nearFull ||
            lastFull != chargeDisplay.lastFull) {
            idleLights();
            updateStatus();
        }
    }
    Job job;
    if (takeJob(job)) {
        keyButton.reset();
        showJob(job);
    }
    if (wakeHeld) {
        if (digitalRead(keyPin)) wakeHeld = false;
    } else
        buttons();

    if (keyButton.waiting()) {
        delay(5);
        return;
    }
    static uint32_t lastScheduleCheck;
    const auto check = millis();
    if ((slides.enabled() || roomAuto) && check - lastScheduleCheck >= 1000 && digitalRead(keyPin) &&
        digitalRead(bootPin) && !busy.load()) {
        lastScheduleCheck = check;
        if (panelDelay() == 0 && !busy.exchange(true)) {
            setState("Ekraan uueneb", indicators::Mode::Work);
            finish(runScheduled());
        }
    }
    if (!busy && digitalRead(keyPin) && digitalRead(bootPin)) gallery.warmVoiceHints();
    const auto inactive = millis() - lastActivity.load();
    roaming.poll(online && digitalRead(keyPin) && digitalRead(bootPin) && (readings.usb || inactive < 110000),
                 busy, inactive > 10000);

    if (online && !busy && inactive >= 30000 && digitalRead(keyPin) && digitalRead(bootPin) && clockReady() &&
        !release::untilCheck(time(nullptr), lastCheck) && release::powered(readings.usb, readings.battery) &&
        !busy.exchange(true)) {
        checkRelease();
    }
    if (readings.onBattery() && digitalRead(keyPin) && millis() - lastActivity.load() > 120000 &&
        !busy.exchange(true)) {
        samplePower(true);
        if (readings.onBattery()) {
            WiFi.mode(WIFI_OFF);
            sleepNow();
        }
        busy = false;
    }
    delay(5);
}
