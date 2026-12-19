#pragma once
#include <algorithm>
#include <cstdint>

// Polyphase conversion via 48 kHz. A 63-tap Hamming-windowed sinc at
// 7 kHz suppresses aliases in the 16 kHz AFE and images on return to Live.
// Each call consumes one complete group, retaining history across packets.
namespace audio {
constexpr float lowpass[] = {
    -0.000107068f, 0.000617040f,  0.000971672f,  0.000573824f, -0.000528361f, -0.001627249f, -0.001638611f,
    0.000000000f,  0.002445811f,  0.003606607f,  0.001718448f, -0.002681278f, -0.006306741f, -0.005303069f,
    0.001147880f,  0.008889616f,  0.011027968f,  0.003582501f, -0.009753866f, -0.018535352f, -0.013062647f,
    0.006444216f,  0.026807078f,  0.029486014f,  0.005269242f, -0.034371365f, -0.059384640f, -0.038251018f,
    0.039690928f,  0.152067958f,  0.251578303f,  0.291252320f, 0.251578303f,  0.152067958f,  0.039690928f,
    -0.038251018f, -0.059384640f, -0.034371365f, 0.005269242f, 0.029486014f,  0.026807078f,  0.006444216f,
    -0.013062647f, -0.018535352f, -0.009753866f, 0.003582501f, 0.011027968f,  0.008889616f,  0.001147880f,
    -0.005303069f, -0.006306741f, -0.002681278f, 0.001718448f, 0.003606607f,  0.002445811f,  0.000000000f,
    -0.001638611f, -0.001627249f, -0.000528361f, 0.000573824f, 0.000971672f,  0.000617040f,  -0.000107068f,
};

template <unsigned Up, unsigned Down> class RateConverter {
    static_assert(Up >= 2 && Down >= 2, "Filter history requires at least two phases");
    float history[32]{};
    unsigned head = 0;

  public:
    void convert(const int16_t (&in)[Down], int16_t (&out)[Up]) {
        unsigned next = 0;
        for (unsigned i = 0; i < Up; ++i) {
            const unsigned time = i * Down;
            while (next <= time / Up) {
                head = (head + 31) & 31;
                history[head] = in[next++];
            }
            float sum = 0;
            unsigned pos = head;
            for (unsigned k = time % Up; k < 63; k += Up)
                sum += lowpass[k] * history[pos++ & 31];
            out[i] = int16_t(std::max(-32768.f, std::min(32767.f, sum * Up)));
        }
        // The last input in a 3-to-2 group also contributes to the next group.
        while (next < Down) {
            head = (head + 31) & 31;
            history[head] = in[next++];
        }
    }
};
using ToVoice = RateConverter<2, 3>;
using ToLive = RateConverter<3, 2>;
} // namespace audio
