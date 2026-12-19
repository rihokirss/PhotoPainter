#include "dither_test.h"
#include "ink.h"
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
    }
    puts("Dither test: common crop, marks, packed colours and four distinct patterns passed");
}
