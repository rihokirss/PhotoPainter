#include "greeting.h"
#include <esp_system.h>

extern const int16_t hello1[] asm("_binary_assets_hello1_pcm_start");
extern const int16_t hello1End[] asm("_binary_assets_hello1_pcm_end");
extern const int16_t hello2[] asm("_binary_assets_hello2_pcm_start");
extern const int16_t hello2End[] asm("_binary_assets_hello2_pcm_end");
extern const int16_t hello3[] asm("_binary_assets_hello3_pcm_start");
extern const int16_t hello3End[] asm("_binary_assets_hello3_pcm_end");

greeting::Clip greeting::next() {
    static unsigned previous = variants;
    previous = choose(esp_random(), previous);
    const int16_t *starts[] = {hello1, hello2, hello3};
    const int16_t *ends[] = {hello1End, hello2End, hello3End};
    return {starts[previous], size_t(ends[previous] - starts[previous])};
}
