#pragma once
#include "photo_tone.h"

// Persisted as a byte. Values 0 and 1 match the original boolean flag.
enum class DitherMode : uint8_t { Photo, Classic, Hybrid };

// The original left-to-right conversion consumes the decoded RGB buffer.
void ditherOriginal(uint8_t *rgb, uint8_t *frame, int width, int height);

// Convert toned RGB to two four-bit ink codes per byte.
bool ditherPhoto(const uint8_t *rgb, uint8_t *frame, int width, int height);

// Input is framed, unadjusted RGB. The output is a packed panel frame.
bool ditherTest(const uint8_t *rgb, uint8_t *frame, int width, int height, int focus, PhotoTone tone = {},
                DitherMode mode = DitherMode::Classic);
