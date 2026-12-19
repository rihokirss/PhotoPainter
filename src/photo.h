#pragma once
#include "panel.h"
#include "smart_crop.h"
#include "dither_test.h"

constexpr size_t maxPhoto = 1800000;
bool renderPhoto(const uint8_t *jpeg, size_t size, uint8_t *frame, PhotoTone tone, bool wide = false,
                 bool *sourceWide = nullptr, SmartCrop *crop = nullptr, DitherMode mode = DitherMode::Photo);

// Returns a new JPEG without source metadata. Caller frees the buffer.
uint8_t *makeThumbnail(const uint8_t *jpeg, size_t size, size_t &written, bool &wide);
