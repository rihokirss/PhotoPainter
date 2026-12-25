#pragma once
#include <Arduino.h>
#include "indicators.h"

constexpr int keyPin = 4;
constexpr int bootPin = 0;
constexpr int greenPin = 42;
constexpr int redPin = 45;

struct Readings {
    float temperature = NAN;
    float humidity = NAN;
    int battery = -1, batteryMv = -1, termination = -1, phase = -1;
    bool usb = false;
    indicators::Charge charge = indicators::Charge::Unknown;
    bool onBattery() const { return charge == indicators::Charge::Battery; }
};

void boardBegin();
const char *boardWakeReason();
void enableButtonWake();
void setLights(indicators::Mode mode);
void readPower(Readings &r);
bool panelSupplyReady();
void printSupply();
Readings measure();
bool audioBegin(bool enhance = true);
void audioEnd();
void resetMicStats();
uint32_t lastProcessingUs();
size_t recordMono(int16_t (&samples)[480]);
void speakMono(const int16_t *samples, size_t count);
#ifdef PHOTOPAINTER_AUDIO_DIAGNOSTICS
void testSpeaker();
void testDuplex();
#endif
void playCue();
bool testMicrophones();
struct MicReport {
    bool dsp = false;
    uint32_t blocks = 0, clipped[2]{};
    int quiet[3]{}, loud[3]{}, peak[3]{};
    int correlation = 0, gain[2]{};
};
extern MicReport micReport;
void startMicMeter();
void finishMicMeter();
