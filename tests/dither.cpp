#include "dither.h"
#include "ink.h"
#include "smart_crop.h"
#include <cassert>
#include <cstdio>
#include <vector>

asm(".section .rodata\n.global "
    "_binary_assets_blue_noise_bin_start\n_binary_assets_blue_noise_bin_start:\n.incbin "
    "\"assets/blue_noise.bin\"\n.text\n");

int main() {
    for (int w : {480, 800}) {
        const int h = 480 * 800 / w;
        std::vector<uint8_t> rgb(w * h * 3), frame(w * h / 2);
        auto at = [&](int q, int x, int y) {
            const int pos = (y + q / 2 * h / 2) * w + x + q % 2 * w / 2;
            return (frame[pos / 2] >> ((1 - pos % 2) * 4)) & 15;
        };
        for (int p = 0; p < w * h; ++p) {
            const auto &v = ink::colors[(p % w) * 6 / w];
            rgb[p * 3] = v.r;
            rgb[p * 3 + 1] = v.g;
            rgb[p * 3 + 2] = v.b;
        }
        assert(ditherTest(rgb.data(), frame.data(), w, h, 400));
        for (int q = 0; q < 4; ++q) {
            for (int x = 10; x < w / 2 - 10; x += 11) {
                assert(at(q, x, 0) == 1);
                const int src = w * 3 / 16 + x * 5 / 4;
                if (src * 6 % w < 12 || src * 6 % w >= w - 12) continue;
                assert(at(q, x, 100) == ink::colors[src * 6 / w].code);
            }
        }
        for (int p = 0; p < w * h; ++p) {
            rgb[3 * p] = (p % w) * 255 / w;
            rgb[3 * p + 1] = (p / w) * 255 / h;
            rgb[3 * p + 2] = 164;
        }
        const auto copy = rgb;
        assert(defaultPhotoTone.valid() && !defaultPhotoTone.processing);
        const PhotoTone bad{0, 0, 0, 2};
        assert(!bad.valid());
        applyTone(rgb.data(), w * h, {20, 70, 25, 0});
        assert(rgb == copy);
        ditherOriginal(rgb.data(), frame.data(), w, h);
        uint32_t hash = 2166136261u;
        for (auto pair : frame) hash = (hash ^ pair) * 16777619u;
        // Golden output of v1.1.3 with neutral sliders.
        assert(hash == (w == 480 ? 0x77e5f599u : 0x2cefe310u));
        rgb = copy;
        assert(ditherPhoto(rgb.data(), frame.data(), w, h));
        assert(rgb == copy);
        for (auto pair : frame)
            for (int code : {pair >> 4, pair & 15})
                assert(code <= 6 && code != 4);

        for (int focus : {144, 216, 656}) {
            assert(ditherTest(rgb.data(), frame.data(), w, h, focus));
            assert(rgb == copy);
            for (int q = 0; q < 4; ++q) {
                int different = 0;
                for (int y = 30; y < h / 2; ++y)
                    for (int x = 0; x < w / 2; ++x) {
                        const int code = at(q, x, y);
                        assert(code >= 0 && code <= 6 && code != 4);
                        different += code != at((q + 1) % 4, x, y);
                    }
                assert(different > 1000);
            }
        }
        // A and D must remain the original +15% references. The hybrid
        // samples switch to blue noise on gradients with negligible contrast.
        assert(ditherTest(rgb.data(), frame.data(), w, h, 400, {0, 15, 0, 1}));
        const auto references = frame;
        assert(ditherTest(rgb.data(), frame.data(), w, h, 400, {0, -20, 0, 1}, DitherMode::Hybrid));
        assert(rgb == copy);
        int changed = 0;
        for (int y = 30; y < h / 2; ++y) {
            for (int q : {0, 3}) {
                int offset = (y + q / 2 * h / 2) * w / 2 + q % 2 * w / 4;
                assert(!memcmp(frame.data() + offset, references.data() + offset, w / 4));
            }
            for (int x = 2; x < w / 2 - 2; ++x) {
                assert(at(1, x, y) == at(3, x, y));
                changed += at(1, x, y) != at(2, x, y);
            }
        }
        assert(changed > 1000);
        // For identical RGB, the normal packed output must match quadrant C
        // except for its letter and border. Include both edges and smooth areas.
        for (int y = h / 4; y < 3 * h / 4; ++y)
            for (int x = w / 4; x < w / 2; ++x)
                if (x % 8 < 4) memset(rgb.data() + (y * w + x) * 3, 32, 3);
        assert(ditherTest(rgb.data(), frame.data(), w, h, 400, {}, DitherMode::Hybrid));
        auto toned = rgb;
        applyTone(toned.data(), w * h, {0, 5, 0, 1});
        const int sw = w * 5 / 8, sh = h * 5 / 8;
        const int start = (h - sh) / 2 * w + (w - sw) / 2;
        std::vector<uint8_t> tile(w * h * 3 / 4), packed(w * h / 8);
        resampleCrop(toned.data() + 3 * start, w, sw, sh, tile.data(), w / 2, h / 2);
        assert(ditherPhoto(tile.data(), packed.data(), w / 2, h / 2));
        for (int y = 30; y < h / 2 - 2; ++y)
            assert(!memcmp(frame.data() + (h / 2 + y) * w / 2 + 1, packed.data() + y * w / 4 + 1, w / 4 - 2));
        // High-contrast vertical stripes force diffusion in both hybrid samples.
        for (int p = 0; p < w * h; ++p)
            memset(rgb.data() + p * 3, (p % w / 3) % 2 ? 200 : 46, 3);
        assert(ditherTest(rgb.data(), frame.data(), w, h, 400, {}, DitherMode::Hybrid));
        for (int y = 32; y < h / 2 - 2; ++y)
            for (int x = 3; x < w / 2 - 3; ++x)
                assert(at(0, x, y) == at(1, x, y) && at(0, x, y) == at(2, x, y));
    }
    puts("Dither test: common crop, marks, packed colours and four distinct patterns passed");
}
