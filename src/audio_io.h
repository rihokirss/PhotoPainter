#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cmath>

namespace audio {
// ES7210 TDM-I2S sends MIC1, MIC3 (DAC reference), MIC2, MIC4. The
// legacy driver receives two 32-bit words, MSB first, per LRCK period.
// ES8311 receives the upper 16 bits of each word on the same clocks.
struct TdmFrame {
    uint32_t left, right;
    int16_t mic(int c) const { return int16_t((c ? right : left) >> 16); }
    int16_t reference() const { return int16_t(left); }
};
static_assert(sizeof(TdmFrame) == 8, "Unexpected I2S word size");

class SpeakerDynamics {
    float gain = 0.1f;

  public:
    void encode(const int16_t *samples, size_t count, TdmFrame *tx) {
        if (!count) return;
        // Peak compressor, 3:1 above 2000. Model the ES8311 +32 dB
        // volume explicitly. Leave ~6 dB headroom even during attack.
        int peak = 1;
        for (size_t i = 0; i < count; ++i)
            peak = std::max(peak, std::abs(int(samples[i])));
        const float target = peak <= 2000 ? 0.1f : 200.f * std::cbrt(peak / 2000.f) / peak;
        // Limit the gain of the entire packet before interpolation so
        // a transient never flattens the peaks of an individual waveform.
        const float ceiling = 410.f / peak;
        gain = std::min(gain, ceiling);
        const float next = std::min({target, ceiling, gain + 0.01f * count / 480});
        const float slope = (next - gain) / count;
        for (size_t i = 0; i < count; ++i) {
            const float level = samples[i] * (gain + slope * (i + 1));
            const int16_t pcm = int16_t(level);
            uint32_t word = uint32_t(pcm) << 16;
            tx[i] = {word, word};
        }
        gain = next;
    }
};
} // namespace audio
