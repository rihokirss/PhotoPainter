#pragma once
#include "panel.h"
#include "smart_crop.h"

constexpr size_t maxPhoto = 1800000;
struct PhotoTone {
    int8_t brightness, saturation, contrast;

    bool valid() const {
        return brightness >= -20 && brightness <= 24 && saturation >= -40 && saturation <= 70 &&
               contrast >= -15 && contrast <= 25;
    }
};
static_assert(sizeof(PhotoTone) == 3, "Stored tone settings");
bool renderPhoto(const uint8_t *jpeg, size_t size, uint8_t *frame, PhotoTone tone, bool wide = false,
                 bool *sourceWide = nullptr, SmartCrop *crop = nullptr, bool compare = false);

// Returns a new JPEG without source metadata. Caller frees the buffer.
uint8_t *makeThumbnail(const uint8_t *jpeg, size_t size, size_t &written, bool &wide);
