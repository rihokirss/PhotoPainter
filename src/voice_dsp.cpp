#include "voice_dsp.h"
#include "audio_rate.h"
#include <Arduino.h>
#include <new>
#include "esp_afe_sr_models.h"

namespace {
const esp_afe_sr_iface_t &afe = ESP_AFE_VC_HANDLE;
// Keep the clock and the network packets at 24 kHz. Both microphone paths
// and the electrical reference must have identical filtering and latency.
struct State {
    audio::ToVoice down[3];
    audio::ToLive up;
    int16_t input[512 * 3]{};
    size_t filled = 0, feedSize = 0, fetchSize = 0;
    int16_t output[512 + 320]{};
    size_t available = 0;
    unsigned warmup = 3;
};
State *state;
esp_afe_sr_data_t *processor;
} // namespace

bool beginVoiceDsp() {
    void *memory = ps_malloc(sizeof(State));
    if (!memory) return false;
    state = new (memory) State{};
    // ESP-SR 1.6 voice communication: two-mic BSS, AEC, SSP noise
    // suppression and digital AGC. No wake word, local VAD or beam steering.
    afe_config_t config{};
    config.aec_init = true;
    config.se_init = true;
    config.voice_communication_init = true;
    config.voice_communication_agc_init = true;
    config.voice_communication_agc_gain = 18;
    config.vad_mode = VAD_MODE_3;
    config.afe_mode = SR_MODE_LOW_COST;
    config.afe_perferred_core = 0;
    config.afe_perferred_priority = 5;
    config.afe_ringbuf_size = 12;
    config.memory_alloc_mode = AFE_MEMORY_ALLOC_MORE_PSRAM;
    config.afe_linear_gain = 1;
    config.pcm_config = {3, 2, 1, 16000};
    config.afe_ns_mode = NS_MODE_SSP;
    processor = afe.create_from_config(&config);
    if (!processor) {
        endVoiceDsp();
        return false;
    }
    state->feedSize = afe.get_feed_chunksize(processor);
    state->fetchSize = afe.get_fetch_chunksize(processor);
    if (!state->feedSize || state->feedSize > 512 || !state->fetchSize || state->fetchSize > 512 ||
        afe.get_samp_rate(processor) != 16000) {
        endVoiceDsp();
        return false;
    }
    return true;
}

void endVoiceDsp() {
    if (processor) afe.destroy(processor);
    processor = nullptr;
    if (state) state->~State();
    free(state);
    state = nullptr;
}

bool voiceDspActive() {
    return processor != nullptr;
}

bool processVoice(const VoiceInput *input, int16_t *mono) {
    if (!processor) return false;
    State &s = *state;
    for (unsigned i = 0; i < 480; i += 3) {
        int16_t down[3][2];
        for (unsigned c = 0; c < 3; ++c) {
            int16_t group[3];
            for (unsigned j = 0; j < 3; ++j)
                group[j] = c == 2 ? input[i + j].reference : input[i + j].mic[c];
            s.down[c].convert(group, down[c]);
        }
        for (unsigned j = 0; j < 2; ++j) {
            for (unsigned c = 0; c < 3; ++c)
                s.input[s.filled * 3 + c] = down[c][j];
            if (++s.filled == s.feedSize) {
                if (afe.feed(processor, s.input) < 0) return false;
                s.filled = 0;
            }
        }
    }
    // Let AEC and the separation task fill their rings before fetching.
    // The delay is fixed, including during simultaneous playback and speech.
    if (s.warmup) {
        --s.warmup;
        memset(mono, 0, 480 * sizeof(int16_t));
        return true;
    }
    while (s.available < 320) {
        auto *result = afe.fetch(processor);
        if (!result || result->ret_value < 0 || !result->data || result->data_size != int(s.fetchSize * 2)) {
            Serial.printf("DSP fetch error %d bytes=%d\n", result ? result->ret_value : -1,
                          result ? result->data_size : 0);
            return false;
        }
        memcpy(s.output + s.available, result->data, result->data_size);
        s.available += s.fetchSize;
    }
    for (unsigned i = 0; i < 160; ++i) {
        int16_t group[2] = {s.output[i * 2], s.output[i * 2 + 1]}, up[3];
        s.up.convert(group, up);
        memcpy(mono + 3 * i, up, sizeof(up));
    }
    s.available -= 320;
    memmove(s.output, s.output + 320, s.available * sizeof(int16_t));
    return true;
}
