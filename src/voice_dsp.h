#pragma once
#include <stdint.h>

// One interleaved I2S frame in microphone order, after unpacking the ADC.
struct VoiceInput {
    int16_t mic[2], reference;
};

bool beginVoiceDsp();
void endVoiceDsp();
bool processVoice(const VoiceInput *input, int16_t *mono);
bool voiceDspActive();
