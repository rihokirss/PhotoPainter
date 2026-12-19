#pragma once
#include <stdint.h>

// RGB has already been framed and toned. The output is a packed panel frame.
bool ditherTest(const uint8_t *rgb, uint8_t *frame, int width, int height, int focus);
