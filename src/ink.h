#pragma once
#include <limits.h>

namespace ink {
struct Ink {
    int r, g, b, code;
};
constexpr Ink colors[] = {{22, 22, 25, 0},  {244, 244, 238, 1}, {247, 205, 36, 2},
                          {200, 44, 37, 3}, {32, 72, 162, 5},   {32, 124, 75, 6}};

inline int nearest(int r, int g, int b) {
    int distance = INT_MAX, best = 0;
    for (int i = 0; i < 6; ++i) {
        const auto &v = colors[i];
        const int dr = r - v.r, dg = g - v.g, db = b - v.b;
        const int score = 3 * dr * dr + 4 * dg * dg + 2 * db * db;
        if (score < distance) {
            distance = score;
            best = i;
        }
    }
    return best;
}
} // namespace ink
