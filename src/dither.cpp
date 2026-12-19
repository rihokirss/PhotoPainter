#include "dither.h"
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
void diffuseTile(const uint8_t *src, int w, int h, uint8_t *out, int rowBytes, int *errors, const Kernel &k) {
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
            pixel(out + y * rowBytes, x, v.code);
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

// A 5x5 luminance range steers a smooth transition. A second, shifted
// threshold field selects between two actual inks, never a fictitious RGB mix.
int detailWeight(const uint8_t *rgb, int w, int h, int x, int y) {
    int lo = 255, hi = 0;
    for (int j = std::max(y - 2, 0); j <= std::min(y + 2, h - 1); ++j) {
        for (int i = std::max(x - 2, 0); i <= std::min(x + 2, w - 1); ++i) {
            const auto p = rgb + 3 * (j * w + i);
            const int light = (54 * p[0] + 183 * p[1] + 19 * p[2]) >> 8;
            lo = std::min(lo, light);
            hi = std::max(hi, light);
        }
    }
    const int t = constrain((hi - lo - 12) * 4, 0, 256);
    return (t * t * (768 - 2 * t)) >> 16;
}

void blueTile(const uint8_t *tile, int w, int h, uint8_t *out, int rowBytes, bool hybrid) {
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            if (hybrid && ranks[((y + 23) % 64) * 64 + (x + 37) % 64] < detailWeight(tile, w, h, x, y))
                continue; // Retain the independently diffused detail pixel.
            const int rank = ranks[(y % 64) * 64 + x % 64] >> 4;
            pixel(out + y * rowBytes, x, mixedInk(tile + 3 * (y * w + x), rank));
        }
        if (y % 16 == 0) delay(1);
    }
}

// The panel and the comparison sheet use different packed row strides.
void hybridTile(const uint8_t *rgb, int w, int h, uint8_t *out, int rowBytes, int *errors) {
    diffuseTile(rgb, w, h, out, rowBytes, errors, filters[0]);
    blueTile(rgb, w, h, out, rowBytes, true);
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

void ditherOriginal(uint8_t *rgb, uint8_t *frame, int width, int height) {
    memset(frame, 0x11, width * height / 2);
    // Match the pre-hybrid renderer, including per-neighbour rounding and clipping.
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            uint8_t *p = rgb + 3 * (y * width + x);
            const auto &v = ink::colors[ink::nearest(p[0], p[1], p[2])];
            pixel(frame + y * (width / 2), x, v.code);
            const int error[] = {p[0] - v.r, p[1] - v.g, p[2] - v.b};
            auto spread = [&](uint8_t *dest, int weight) {
                for (int c = 0; c < 3; ++c)
                    dest[c] = constrain(dest[c] + error[c] * weight / 16, 0, 255);
            };
            if (x + 1 < width) spread(p + 3, 7);
            if (y + 1 < height) {
                auto below = p + width * 3;
                if (x) spread(below - 3, 3);
                spread(below, 5);
                if (x + 1 < width) spread(below + 3, 1);
            }
        }
        if (y % 40 == 0) delay(1);
    }
}

bool ditherPhoto(const uint8_t *rgb, uint8_t *frame, int width, int height) {
    if (!rgb || !frame || width <= 0 || width % 2 || height <= 0) return false;
    auto errors = static_cast<int *>(ps_malloc(width * 9 * sizeof(int)));
    if (!errors) return false;
    memset(frame, 0x11, width * height / 2);
    hybridTile(rgb, width, height, frame, width / 2, errors);
    free(errors);
    return true;
}

bool ditherTest(const uint8_t *rgb, uint8_t *frame, int width, int height, int focus, PhotoTone tone,
                DitherMode mode) {
    const int w = width / 2, h = height / 2;
    const int sw = width * 5 / 8, sh = height * 5 / 8;
    const int left = width > height ? constrain(focus - sw / 2, 0, width - sw) : (width - sw) / 2;
    const int top = width < height ? constrain(focus - sh / 2, 0, height - sh) : (height - sh) / 2;
    auto tile = static_cast<uint8_t *>(ps_malloc(w * h * 3));
    auto errors = static_cast<int *>(ps_malloc(w * 9 * sizeof(int)));
    auto region = static_cast<uint8_t *>(ps_malloc(sw * sh * 3));
    if (!tile || !errors || !region) {
        free(tile);
        free(errors);
        free(region);
        return false;
    }
    // With adjustments off, only the comparison sheet's labelled settings apply.
    if (!tone.processing) tone = {0, 0, 0, 1};
    auto prepare = [&](int saturation) {
        for (int y = 0; y < sh; ++y)
            memcpy(region + 3 * y * sw, rgb + 3 * ((top + y) * width + left), 3 * sw);
        PhotoTone adjusted = tone;
        adjusted.saturation = saturation;
        applyTone(region, sw * sh, adjusted);
        resampleCrop(region, sw, sw, sh, tile, w, h);
    };
    const bool hybrid = mode == DitherMode::Hybrid;
    prepare(hybrid ? 15 : tone.saturation);
    memset(frame, 0x11, width * height / 2);
    // Render C last so A, B and D share the very same +15% input.
    for (int q : {0, 1, 3, 2}) {
        auto out = frame + (q / 2) * h * w + (q % 2) * (w / 2);
        if (q == 3)
            blueTile(tile, w, h, out, w, false);
        else if (hybrid && q != 0) {
            if (q == 2) prepare(defaultPhotoTone.saturation);
            hybridTile(tile, w, h, out, w, errors);
        } else
            diffuseTile(tile, w, h, out, w, errors, filters[q]);
        mark(out, w, h, q);
    }
    free(region);
    free(errors);
    free(tile);
    return true;
}
