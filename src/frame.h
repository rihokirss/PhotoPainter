#pragma once
#include "board.h"
#include "ai.h"
#include "gallery.h"
#include "jobs.h"
#include "key_button.h"
#include "roaming.h"

// The Arduino loop owns the board and all long-running jobs. HTTP handlers
// schedule one command at a time; they never start a second display refresh.
class Frame {
  public:
    void setup();
    void loop();

  private:
    Preferences prefs;
    Roaming roaming;
    Gallery gallery;
    Readings readings;
    indicators::ChargeDisplay chargeDisplay;
    void samplePower(bool sensors = false);
    String apiKey;
    const char *keyResult = "";
    bool keyError = false;
    uint32_t keyRevision = 0;
    void changeKey(Job job);
    String state = "Valmis";
    bool failed = false, quietLights = false;
    bool blinkingError = false;
    uint32_t errorSince = 0;
    uint32_t lastSeconds = 0;
    uint32_t startedLive = 0;
    VoiceStartup lastStart;
    bool online = false;
    String localName;
    uint32_t advertisedIP = 0;
    bool mdnsRunning = false;
    String advertisedName;
    bool removeAlias();
    void stopAdvertising();
    bool advertise();
    bool wakeHeld = false;
    KeyButton keyButton;
    slideshow::Plan slides;
    slideshow::Round dailyRound;
    uint32_t scheduleStart = 0;
    time_t dailyDue = 0;
    void sleepNow();
    uint32_t lastCheck = 0;
    const char *updateResult = "";
    void checkRelease();
    bool roomAuto = false, powerSaver = false;
    uint32_t intervalMinutes() const;
    uint32_t panelDelay();
    const char *runScheduled();

    bool autoDescribe = false;
    unsigned audioGaps = 0, queueMs = 0, duplexMs = 0;
    uint32_t gapRxMs = 0, gapDspUs = 0, maxDspUs = 0;
    void printStatus();
    WifiProfiles networks;
    unsigned triedNetworks = 0;
    int joiningNetwork = -1;
    void connectWifi();
    void chooseNetwork();
    void setupWifi();
    void scanWifi(bool setup = false);
    bool saveNetworks(const WifiProfiles &next);
    bool tryNetwork(const WifiProfile &next, bool setup);
    void leaveNetwork();
    void recoverWifi();
    void changeWifi(Job job);
    void serialControl();
    bool clockReady();
    void updateStatus();
    void idleLights();
    void setState(const char *message, indicators::Mode mode = indicators::Mode::Off);
    void finish(const char *error = nullptr);
    const char *describeMissing(uint32_t id, bool cropOnly = false);
    void showJob(Job job);
    const char *aiUnavailable();
    void voice();
    void createImage(const String &prompt);
    void buttons();
};
