#pragma once
#include <Arduino.h>
#include <functional>

// Cumulative milestones from KEY release. RAM only, no audio or transcript.
struct VoiceStartup {
    uint32_t keyWait = 0, wifi = 0, context = 0, local = 0, connected = 0;
    uint32_t greeting = 0, cue = 0, ready = 0, firstPacket = 0, speech = 0;
};

enum class VoiceAction { None, Show, Generate, Favorite, Surprise };

struct Conversation {
    VoiceAction action = VoiceAction::None;
    VoiceStartup startup;
    String prompt;
    uint32_t trashId = 0;
    const char *error = nullptr;
    uint32_t seconds = 0;
    bool closed = false, connectionFailed = false;
    unsigned gaps = 0, queueMs = 0, duplexMs = 0;
    uint32_t gapRxMs = 0, gapDspUs = 0, maxDspUs = 0;
};

using VoiceUpdate = std::function<void(const char *)>;
Conversation talk(const String &key, const String &hints, bool wide, uint32_t trashId, const String &title,
                  uint32_t released, const VoiceUpdate &update);
size_t generate(const String &key, const String &prompt, uint8_t *jpeg, int &status, bool wide);
