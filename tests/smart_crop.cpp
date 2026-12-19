#include "smart_crop.h"
#include <cassert>
#include <vector>

int main() {
    assert(!SmartCrop::subject(-1, 200, false).valid());
    assert(!SmartCrop::subject(100, 100, true).valid());
    assert(!SmartCrop::subject(0, 1001, true).valid());
    for (bool wide : {false, true}) {
        for (int lo = 0; lo < 1000; lo += 5) {
            for (int hi = lo + 1; hi <= 1000; hi += 7) {
                auto crop = SmartCrop::subject(lo, hi, wide);
                assert(crop.valid() && crop.ai && crop.wide == wide);
                assert(crop.start * 1000 <= lo * 800);
                assert((crop.start + crop.span) * 1000 >= hi * 800);
                assert(crop.focusStart() >= 0 && crop.focusStart() + SmartCrop::window <= 800);
                const int center = crop.start * 2 + crop.span;
                const int viewCenter = crop.focusStart() * 2 + SmartCrop::window;
                assert(center == viewCenter || center == viewCenter + 1);
            }
        }
        auto top = SmartCrop::subject(15, 235, wide), bottom = SmartCrop::subject(800, 990, wide);
        assert(top.focusStart() == 0);
        assert(bottom.focusStart() == 512);
        assert(SmartCrop::subject(20, 980, wide).focusStart() == 256);
        assert(SmartCrop(106, 642, wide, true).focusStart() == 283);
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
