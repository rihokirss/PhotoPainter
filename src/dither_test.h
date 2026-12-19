#pragma once
#include "photo_tone.h"

// Persisted as a byte. Values 0 and 1 match the original boolean flag.
enum class DitherMode : uint8_t { Photo, Classic, Hybrid };

// Input is framed, unadjusted RGB. The output is a packed panel frame.
bool ditherTest(const uint8_t *rgb, uint8_t *frame, int width, int height, int focus, PhotoTone tone = {},
                DitherMode mode = DitherMode::Classic);
