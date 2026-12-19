#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace greeting {
constexpr unsigned variants = 3;
// Pick uniformly among the other two after the first greeting.
inline unsigned choose(uint32_t random, unsigned previous) {
    if (previous >= variants) return random % variants;
    return (previous + 1 + random % (variants - 1)) % variants;
}

struct Clip {
    const int16_t *samples;
    size_t count;
};

Clip next();

// The DMA queue preserves the gap at the end of the clip before the cue.
// A detected interruption skips both the remaining greeting and the cue.
class Playback {
    Clip clip;
    bool pending = true;

  public:
    explicit Playback(Clip selected) : clip(selected) {}
    Clip take(size_t frame, bool interrupted) {
        if (interrupted) {
            clip.count = 0;
            pending = false;
        }
        const size_t n = std::min(frame, clip.count);
        Clip block{clip.samples, n};
        clip.samples += n;
        clip.count -= n;
        return block;
    }
    bool cue(bool ready) {
        if (!pending || clip.count || !ready) return false;
        pending = false;
        return true;
    }
};
} // namespace greeting
