#pragma once
#include <Arduino.h>

struct PhotoTone {
    int8_t brightness, saturation, contrast, processing;

    bool valid() const {
        return (processing == 0 || processing == 1) && brightness >= -20 && brightness <= 24 &&
               saturation >= -40 && saturation <= 70 && contrast >= -15 && contrast <= 25;
    }
};
constexpr PhotoTone defaultPhotoTone{0, 5, 0, 0};
static_assert(sizeof(PhotoTone) == 4, "Stored tone settings");

// Work in sRGB before error diffusion. Keep neutral pixels neutral and
// use the same luminance weights as the SVG saturation matrix in the UI.
inline void applyTone(uint8_t *rgb, size_t pixels, PhotoTone tone) {
    if (!tone.processing || (!tone.brightness && !tone.contrast && !tone.saturation)) return;
    uint8_t lut[256];
    for (int i = 0; i < 256; ++i) {
        const float lifted = i + tone.brightness * i * (255 - i) / 6375.f;
        const int value = lroundf(127.5f + (lifted - 127.5f) * (1 + tone.contrast / 100.f));
        lut[i] = constrain(value, 0, 255);
    }
    for (size_t i = 0; i < pixels; ++i, rgb += 3) {
        int r = lut[rgb[0]], g = lut[rgb[1]], b = lut[rgb[2]];
        const int gray = (213 * r + 715 * g + 72 * b + 500) / 1000;
        const auto color = [&](int v) {
            const int adjusted = v + (v - gray) * tone.saturation / 100;
            return constrain(adjusted, 0, 255);
        };
        rgb[0] = color(r);
        rgb[1] = color(g);
        rgb[2] = color(b);
    }
}
