#pragma once
#include "photo.h"
#include <atomic>

enum class Action {
    Show,
    DitherTest,
    HybridTest,
    Rotate,
    Upload,
    Generate,
    Climate,
    MeasureRoom,
    RefocusRoom,
    RoomMode,
    Orientation,
    Slides,
    Surprise,
    Wifi,
    ScanWifi,
    LocalName,
    CheckRelease,
    LightMode,
    TestLights,
    ForgetWifi,
    JoinSaved,
    SetKey,
    RemoveKey,
    CheckKey,
    Brightness,
    Describe,
    Crop,
    AutoDescribe,
    TrashCurrent
};
struct Job {
    Action action;
    uint32_t id;
    uint8_t *payload; // Owned by the consumer after successful queue insertion.
    size_t size;
    PhotoTone tone;
};

extern std::atomic<bool> busy, galleryChanged;
extern std::atomic<uint32_t> lastActivity;
bool takeJob(Job &job);
