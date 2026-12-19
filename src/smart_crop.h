#pragma once
#include <algorithm>
#include <stdint.h>
#include <cstdlib>

// Original photos are always 480x800 or 800x480 (sometimes at 2x).
// Only the long axis needs a crop when switching orientation.
struct SmartCrop {
    int start = 0, span = 0;
    bool wide = false, ai = false;

    SmartCrop() = default;
    SmartCrop(int first, int length, bool landscape, bool vision)
        : start(first), span(length), wide(landscape), ai(vision) {}

    static constexpr int window = 288; // 480 × 288 has the panel aspect ratio.
    bool valid() const { return start >= 0 && span >= window && span <= 800 && start <= 800 - span; }
    // Keep the stored subject bounds intact. A valid interval contains
    // the entire window, even for a subject at either edge.
    int focusStart() const { return start + (span - window) / 2; }

    static SmartCrop subject(int low, int high, bool wide) {
        if (low < 0 || high > 1000 || high <= low) return {};
        const int first = std::max(0, low * 800 / 1000 - 16);
        const int last = std::min(800, (high * 800 + 999) / 1000 + 16);
        const int span = std::max(288, last - first);
        return {std::max(0, std::min(800 - span, (first + last - span) / 2)), span, wide, true};
    }

    // Offline fallback. Prefer broad regions of detail over isolated edges.
    static SmartCrop local(const uint8_t *rgb, bool wide) {
        const int width = wide ? 800 : 480;
        int detail[40]{};
        for (int y = 4; y < (wide ? 480 : 800); y += 4) {
            for (int x = 4; x < width; x += 4) {
                const auto p = rgb + 3 * (y * width + x);
                int contrast = 0;
                for (int c = 0; c < 3; ++c)
                    contrast += std::abs(int(p[c]) - p[c - 12]) + std::abs(int(p[c]) - p[c - 12 * width]);
                detail[(wide ? x : y) / 20] += std::min(contrast, 360);
            }
        }
        int peak = 0;
        for (int v : detail)
            peak = std::max(peak, v);
        if (!peak) return {0, 800, wide, false};
        // The middle 90% of weighted detail excludes most border noise.
        int total = 0;
        for (auto &v : detail) {
            v = std::max(0, v - peak / 5);
            total += v;
        }
        int lo = 0, hi = 39, left = total / 20, right = total / 20;
        while (lo < hi && detail[lo] <= left)
            left -= detail[lo++];
        while (hi > lo && detail[hi] <= right)
            right -= detail[hi--];
        const int span = std::min(800, std::max(400, (hi - lo + 1) * 20 + 48));
        return {std::max(0, std::min(800 - span, (hi + lo + 1) * 10 - span / 2)), span, wide, false};
    }
};

struct CropAxis {
    int a, b, weight;
    static CropAxis sample(int index, int source, int destination) {
        const int pos = std::max(0, ((2 * index + 1) * source * 128 / destination) - 128);
        return {pos >> 8, std::min(source - 1, (pos >> 8) + 1), pos & 255};
    }
};

// Bilinear resampling before palette conversion. The decoder may already
// have clipped a high-resolution JPEG to the selected source rectangle.
inline void resampleCrop(const uint8_t *src, int stride, int width, int height, uint8_t *out, int w, int h) {
    for (int y = 0; y < h; ++y) {
        const auto row = CropAxis::sample(y, height, h);
        const auto top = src + row.a * stride * 3, bottom = src + row.b * stride * 3;
        for (int x = 0; x < w; ++x) {
            const auto col = CropAxis::sample(x, width, w);
            for (int c = 0; c < 3; ++c) {
                const int i = col.a * 3 + c, j = col.b * 3 + c;
                const int a = top[i] * (256 - col.weight) + top[j] * col.weight;
                const int b = bottom[i] * (256 - col.weight) + bottom[j] * col.weight;
                *out++ = (a * (256 - row.weight) + b * row.weight + 32768) >> 16;
            }
        }
    }
}
