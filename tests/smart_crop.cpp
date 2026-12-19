#include "smart_crop.h"
#include <cassert>
#include <vector>

int main() {
    assert(!SmartCrop::point(-1, false).valid() && !SmartCrop::point(1001, true).valid());
    for (bool wide : {false, true}) {
        for (int coordinate = 0; coordinate <= 1000; ++coordinate) {
            auto crop = SmartCrop::point(coordinate, wide);
            assert(crop.valid() && crop.ai && crop.wide == wide && crop.span == 288);
            const int center = (coordinate * 800 + 500) / 1000;
            assert(crop.focusStart() == std::max(0, std::min(512, center - 144)));
        }
        auto bottom = SmartCrop::point(999, wide);
        assert(SmartCrop::point(270, wide).focusStart() == 72);
        auto legacy = SmartCrop(106, 642, wide, true);
        assert(legacy.focusStart() == 283);
        for (int start : {0, 72, 512}) {
            legacy.manual = start;
            assert(legacy.focusStart() == start);
        }
        for (int start : {-1, 513}) {
            legacy.manual = start;
            assert(legacy.focusStart() == 283);
        }
        assert(SmartCrop(106, 643, wide, true).focusStart() == 283);
        std::vector<uint8_t> rgb(800 * 480 * 3, 0), dest(rgb.size());
        assert(SmartCrop::local(rgb.data(), wide).span == 800);
        const int stride = wide ? 800 : 480;
        for (int y = 0; y < (wide ? 480 : 800); ++y)
            for (int x = 0; x < stride; ++x)
                if ((wide ? x : y) >= 512) {
                    const int at = (y * stride + x) * 3;
                    rgb[at] = 220;
                    rgb[at + 1] = ((x / 4 + y / 4) % 2) * 255;
                }
        auto local = SmartCrop::local(rgb.data(), wide);
        assert(!local.ai && local.valid() && local.start > 0 && local.start + local.span == 800);
        resampleCrop(rgb.data() + bottom.focusStart() * 3 * (wide ? 1 : stride), stride, wide ? 288 : 480,
                     wide ? 480 : 288, dest.data(), wide ? 480 : 800, wide ? 800 : 480);
        for (size_t i = 0; i < dest.size(); i += 3)
            assert(dest[i] == 220 && !dest[i + 2]);
    }
}
