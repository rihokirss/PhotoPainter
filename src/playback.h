#pragma once
#include <cstddef>
#include <cstdint>
#include <algorithm>

// Playout policy for a continuous 24 kHz mono stream. Keep capture running
// while waiting for the initial cushion, and refill after a short read.
// Flush the tail even when no further samples arrive.
class Playback {
  public:
    static constexpr size_t sampleRate = 24000;
    size_t take(size_t available, size_t frame, uint32_t now, bool speaking) {
        if (!primed) {
            if (!available) {
                waiting = false;
                return 0;
            }
            if (!waiting) {
                waiting = true;
                began = now;
            }
            // The uplink queue reached 220 ms in a voice test. Refill a little deeper
            // after a short read, without delaying capture or discarding PCM.
            const uint32_t targetMs = gaps ? 320 : 240;
            if (available < sampleRate * targetMs / 1000 && now - began < targetMs + 60) return 0;
            primed = true;
            waiting = false;
        }
        if (available < frame) {
            if (speaking) ++gaps;
            primed = false;
        }
        return std::min(frame, available);
    }
    unsigned gaps = 0;

  private:
    uint32_t began = 0;
    bool primed = false, waiting = false;
};
