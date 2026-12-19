#include "audio_rate.h"
#include "audio_io.h"
#include <cassert>
#include <cmath>
#include <cstdio>

static double roundTrip(int hz) {
    audio::ToVoice down;
    audio::ToLive up;
    double sum = 0, power = 0;
    for (int i = 0; i < 24000; i += 3) {
        int16_t input[3], low[2], output[3];
        for (int j = 0; j < 3; ++j)
            input[j] = int16_t(20000 * sin((i + j) * 6.283185307179586 * hz / 24000));
        down.convert(input, low);
        up.convert(low, output);
        if (i < 480) continue;
        for (int j = 0; j < 3; ++j) {
            sum += double(output[j]) * output[j];
            power += double(input[j]) * input[j];
        }
    }
    return 10 * log10(sum / power);
}

int main() {
    const audio::TdmFrame rx{0xfffe0003, 0x7fff0000};
    assert(rx.mic(0) == -2 && rx.mic(1) == 32767 && rx.reference() == 3);
    audio::SpeakerDynamics limiter;
    audio::TdmFrame tx[480];
    int16_t block[480] = {-32768, 32767};
    limiter.encode(block, 480, tx);
    assert(tx[0].mic(0) == -410 && tx[0].mic(1) == -410);
    assert(tx[1].mic(0) == 409 && tx[1].reference() == 0);
    block[0] = block[1] = 1000;
    limiter.encode(block, 480, tx);
    assert(tx[0].mic(0) > 0 && tx[0].mic(0) < 100);
    for (int i = 0; i < 10; ++i)
        limiter.encode(block, 480, tx);
    assert(tx[0].mic(0) == 100);
    // After a loud burst and a long silence the next cue must be audible.
    std::fill_n(block, 480, 8000);
    limiter.encode(block, 480, tx);
    limiter.encode(block, 480, tx);
    assert(tx[479].mic(0) >= 316 && tx[479].mic(0) <= 318);
    std::fill_n(block, 480, 0);
    for (int i = 0; i < 50; ++i)
        limiter.encode(block, 480, tx);
    std::fill_n(block, 480, 800);
    limiter.encode(block, 480, tx);
    assert(tx[0].mic(0) == 80 && tx[479].mic(0) == 80);
    for (int hz : {100, 350, 1000, 2000, 3500, 5000, 6000}) {
        const double db = roundTrip(hz);
        printf("%d Hz  %.2f dB\n", hz, db);
        assert(std::abs(db) < 0.6);
    }
    for (int hz : {8500, 9500, 11000}) {
        const double db = roundTrip(hz);
        printf("%d Hz  %.2f dB\n", hz, db);
        assert(db < -40);
    }
}
