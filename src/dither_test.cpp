#include "dither_test.h"
#include "ink.h"
#include "smart_crop.h"
#include <Arduino.h>

namespace {
extern const uint8_t ranks[] asm("_binary_assets_blue_noise_bin_start");

struct Kernel {
    int divisor;
    int rows[3][5];
};
// Each row is traversed in the opposite direction to the preceding row.
constexpr Kernel filters[] = {
    {16, {{0, 0, 0, 7, 0}, {0, 3, 5, 1, 0}, {0, 0, 0, 0, 0}}},
    {48, {{0, 0, 0, 7, 5}, {3, 5, 7, 5, 3}, {1, 3, 5, 3, 1}}},
    {42, {{0, 0, 0, 8, 4}, {2, 4, 8, 4, 2}, {1, 2, 4, 2, 1}}},
};

inline void pixel(uint8_t *row, int x, int code) {
    uint8_t &pair = row[x / 2];
    pair = x % 2 ? (pair & 0xf0) | code : (pair & 15) | (code << 4);
}

// Keep weighted errors until the destination pixel is quantized. No errors
// or scan direction are shared between the three independent samples.
void diffuseTile(const uint8_t *src, int w, int h, uint8_t *out, int *errors, const Kernel &k) {
    const int stride = w * 3;
    memset(errors, 0, 3 * stride * sizeof(int));
    for (int y = 0; y < h; ++y) {
        const int step = y % 2 ? -1 : 1;
        int *row = errors + (y % 3) * stride;
        for (int x = step > 0 ? 0 : w - 1; x >= 0 && x < w; x += step) {
            const auto p = src + y * stride + x * 3;
            int value[3];
            for (int c = 0; c < 3; ++c) {
                const int e = row[3 * x + c];
                const int delta = (e + (e < 0 ? -1 : 1) * (k.divisor / 2)) / k.divisor;
                value[c] = constrain(p[c] + delta, 0, 255);
            }
            const auto &v = ink::colors[ink::nearest(value[0], value[1], value[2])];
            pixel(out + y * w, x, v.code);
            const int error[] = {value[0] - v.r, value[1] - v.g, value[2] - v.b};
            for (int dy = 0; dy <= 2 && y + dy < h; ++dy) {
                auto dest = errors + ((y + dy) % 3) * stride;
                for (int dx = dy ? -2 : 1; dx <= 2; ++dx) {
                    const int weight = k.rows[dy][dx + 2], col = x + step * dx;
                    if (!weight || col < 0 || col >= w) continue;
                    for (int c = 0; c < 3; ++c)
                        dest[col * 3 + c] += error[c] * weight;
                }
            }
        }
        memset(row, 0, stride * sizeof(int));
        if (y % 32 == 0) delay(1);
    }
}

// Approximate the target by a 16-part ink mix, then select an ink by
// luminance order using the blue-noise threshold at this location.
int mixedInk(const uint8_t *p, int rank) {
    int counts[6]{}, r = 0, g = 0, b = 0;
    for (int i = 0; i < 16; ++i) {
        const int index = ink::nearest(p[0] + r, p[1] + g, p[2] + b);
        ++counts[index];
        const auto &v = ink::colors[index];
        r += p[0] - v.r;
        g += p[1] - v.g;
        b += p[2] - v.b;
    }
    for (int index : {0, 4, 3, 5, 2, 1}) {
        rank -= counts[index];
        if (rank < 0) return ink::colors[index].code;
    }
    return 1;
}

void mark(uint8_t *out, int w, int h, int quadrant) {
    // White gutters and a small black-on-white A–D key in the corner.
    constexpr uint8_t letters[][7] = {{14, 17, 17, 31, 17, 17, 17},
                                      {30, 17, 17, 30, 17, 17, 30},
                                      {15, 16, 16, 16, 16, 16, 15},
                                      {30, 17, 17, 17, 17, 17, 30}};
    for (int y = 0; y < h; ++y) {
        auto row = out + y * w;
        row[0] = row[w / 2 - 1] = 0x11;
        if (y < 2 || y >= h - 2) memset(row, 0x11, w / 2);
        if (y >= 30) continue;
        memset(row, 0x11, 13);
        if (y >= 5 && y < 26)
            for (int x = 5; x < 20; ++x)
                if (letters[quadrant][(y - 5) / 3] & (16 >> ((x - 5) / 3))) pixel(row, x, 0);
    }
}
} // namespace

bool ditherTest(const uint8_t *rgb, uint8_t *frame, int width, int height, int focus) {
    const int w = width / 2, h = height / 2;
    const int sw = width * 5 / 8, sh = height * 5 / 8;
    const int left = width > height ? constrain(focus - sw / 2, 0, width - sw) : (width - sw) / 2;
    const int top = width < height ? constrain(focus - sh / 2, 0, height - sh) : (height - sh) / 2;
    auto tile = static_cast<uint8_t *>(ps_malloc(w * h * 3));
    auto errors = static_cast<int *>(ps_malloc(w * 9 * sizeof(int)));
    if (!tile || !errors) {
        free(tile);
        free(errors);
        return false;
    }
    resampleCrop(rgb + 3 * (top * width + left), width, sw, sh, tile, w, h);
    memset(frame, 0x11, width * height / 2);
    for (int q = 0; q < 4; ++q) {
        auto out = frame + (q / 2) * h * w + (q % 2) * (w / 2);
        if (q < 3) {
            diffuseTile(tile, w, h, out, errors, filters[q]);
        } else {
            for (int y = 0; y < h; ++y) {
                for (int x = 0; x < w; ++x) {
                    const int rank = ranks[(y % 64) * 64 + x % 64] >> 4;
                    pixel(out + y * w, x, mixedInk(tile + 3 * (y * w + x), rank));
                }
                if (y % 16 == 0) delay(1);
            }
        }
        mark(out, w, h, q);
    }
    free(errors);
    free(tile);
    return true;
}
