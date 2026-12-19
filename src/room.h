#pragma once
#include "panel.h"
#include "smart_crop.h"

// Keep the persisted layout compatible with the original illustrated view.
constexpr uint8_t roomIllustrated = 1, roomWithPhoto = 2;
constexpr int roomHeaderRows = 276;
constexpr size_t roomHeaderBytes = roomHeaderRows * panel::width / 2;

constexpr int roomSideWidth = 288;
constexpr size_t roomSideBytes = roomSideWidth * panel::width / 2;
struct RoomSample {
    uint8_t valid;
    char temperature[9];
    char humidity[5];
    char date[22];
};

RoomSample sampleRoom(float temperature, float humidity);
// The photo has already been fitted to the panel without a smart crop.
void cropRoomHeader(uint8_t *header, const uint8_t *photo, bool fromLandscape, const SmartCrop &crop);
void cropRoomSide(uint8_t *side, const uint8_t *photo, bool fromLandscape, const SmartCrop &crop);
void drawRoom(uint8_t *frame, const RoomSample &sample, const uint8_t *header = nullptr, bool wide = false);
constexpr size_t roomBmpSize = 118 + panel::frameSize;
uint8_t *makeRoomBmp(const RoomSample &sample, const uint8_t *header = nullptr, bool wide = false);
