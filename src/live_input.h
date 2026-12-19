#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>

// Live handles overlapping turns once connected. Only a separate
// answer after the delete question may reach the confirmation parser.
enum class InputMode { Conversation, DeleteQuestion, DeleteAnswer, Finishing };

inline bool prepareLiveInput(int16_t *samples, size_t count, size_t capacity, InputMode mode, bool quiet) {
    const bool transmit = mode == InputMode::Conversation || (mode == InputMode::DeleteAnswer && quiet);
    std::fill(samples + (transmit ? count : 0), samples + capacity, int16_t(0));
    return transmit;
}
