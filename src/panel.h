#pragma once

#include <Arduino.h>

namespace panel {
constexpr int width = 480;
constexpr int height = 800;
constexpr size_t frameSize = width * height / 2;

inline size_t sourcePixel(int x, int y, bool wide, bool flipped) {
    // The physical top edge is opposite the scan origin in landscape.
    if (flipped != wide) {
        x = height - 1 - x;
        y = width - 1 - y;
    }
    return wide ? y * height + x : x * width + (width - 1 - y);
}

void begin();
bool display(const uint8_t *frame, bool flipped, bool wide);
} // namespace panel
