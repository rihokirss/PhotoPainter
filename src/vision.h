#pragma once
#include "catalog.h"

// Returns HTTP status on failure or a local error when encoding/parsing fails.
const char *describePhoto(const String &key, const uint8_t *jpeg, size_t size, PhotoDetails &details);
