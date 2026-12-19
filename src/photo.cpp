#include "photo.h"
#include <esp_jpg_decode.h>
#include <img_converters.h>

namespace {
struct Decoder {
    const uint8_t *input;
    size_t size;
    uint8_t *rgb;
    bool dimensionsOk;
    int width, height;
    int left, top, regionWidth, regionHeight;
};

// Only baseline JPEGs in the supported sizes in either orientation reach the decoder.
// Choosing the scale up front avoids a failed full-size decode for AI photos.
bool jpegScale(const uint8_t *jpeg, size_t size, jpg_scale_t &scale, bool &wide) {
    size_t pos = 2;
    while (pos < size && jpeg[pos] == 0xff) {
        while (pos < size && jpeg[pos] == 0xff)
            ++pos;
        if (size - pos < 3) return false;
        const uint8_t marker = jpeg[pos++];
        const size_t length = (jpeg[pos] << 8) | jpeg[pos + 1];
        if (length < 2 || length > size - pos || marker == 0xda || marker == 0xd9) return false;
        if (marker == 0xc0 && length >= 8) {
            const int height = (jpeg[pos + 3] << 8) | jpeg[pos + 4];
            const int width = (jpeg[pos + 5] << 8) | jpeg[pos + 6];
            wide = width > height;
            const int w = wide ? panel::height : panel::width, h = wide ? panel::width : panel::height;
            if (width == w && height == h)
                scale = JPG_SCALE_NONE;
            else if (width == w * 2 && height == h * 2)
                scale = JPG_SCALE_2X;
            else
                return false;
            return true;
        }
        pos += length;
    }
    return false;
}

size_t readJpeg(void *context, size_t offset, uint8_t *dest, size_t count) {
    auto &source = *static_cast<Decoder *>(context);
    if (offset >= source.size) return 0;
    count = std::min(count, source.size - offset);
    if (dest) memcpy(dest, source.input + offset, count);
    return count;
}

bool readBlock(void *context, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t *block) {
    auto &decoder = *static_cast<Decoder *>(context);
    if (!block) {
        decoder.dimensionsOk = w == decoder.width && h == decoder.height;
        return decoder.dimensionsOk;
    }
    if (!decoder.dimensionsOk) return false;
    if (x + w > decoder.width || y + h > decoder.height) return false;
    const int stride = decoder.regionWidth ? decoder.regionWidth : decoder.width;
    const int first = std::max(int(x), decoder.left);
    const int last = std::min(int(x + w), decoder.left + stride);
    if (first >= last) return true;
    const int bottom = decoder.regionHeight ? decoder.top + decoder.regionHeight : decoder.height;
    for (int line = std::max(int(y), decoder.top); line < std::min(int(y + h), bottom); ++line) {
        memcpy(decoder.rgb + ((line - decoder.top) * stride + first - decoder.left) * 3,
               block + ((line - y) * w + first - x) * 3, (last - first) * 3);
    }
    return true;
}

struct Ink {
    int r, g, b, code;
};
constexpr Ink inks[] = {{22, 22, 25, 0},  {244, 244, 238, 1}, {247, 205, 36, 2},
                        {200, 44, 37, 3}, {32, 72, 162, 5},   {32, 124, 75, 6}};

void diffuse(uint8_t *pixel, const int error[3], int weight) {
    for (int i = 0; i < 3; i++) {
        const int value = pixel[i] + error[i] * weight / 16;
        pixel[i] = constrain(value, 0, 255);
    }
}

// Work in sRGB before error diffusion. Keep neutral pixels neutral and
// use the same luminance weights as the SVG saturation matrix in the UI.
void applyTone(uint8_t *rgb, size_t pixels, PhotoTone tone) {
    if (!tone.brightness && !tone.contrast && !tone.saturation) return;
    uint8_t lut[256];
    for (int i = 0; i < 256; ++i) {
        const float lifted = i + tone.brightness * i * (255 - i) / 6375.f;
        const int value = lroundf(127.5f + (lifted - 127.5f) * (1 + tone.contrast / 100.f));
        lut[i] = constrain(value, 0, 255);
    }
    for (size_t i = 0; i < pixels; ++i, rgb += 3) {
        int r = lut[rgb[0]], g = lut[rgb[1]], b = lut[rgb[2]];
        const int gray = (213 * r + 715 * g + 72 * b + 500) / 1000;
        const auto color = [&](int v) {
            const int adjusted = v + (v - gray) * tone.saturation / 100;
            return constrain(adjusted, 0, 255);
        };
        rgb[0] = color(r);
        rgb[1] = color(g);
        rgb[2] = color(b);
    }
}

void dither(uint8_t *rgb, uint8_t *frame, int width, int height) {
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            const int pos = y * width + x;
            auto p = rgb + 3 * pos;
            int distance = INT_MAX;
            const Ink *best = inks;
            for (const auto &ink : inks) {
                int dr = p[0] - ink.r, dg = p[1] - ink.g, db = p[2] - ink.b;
                int score = 3 * dr * dr + 4 * dg * dg + 2 * db * db;
                if (score < distance) {
                    distance = score;
                    best = &ink;
                }
            }
            if (x % 2)
                frame[pos / 2] |= best->code;
            else
                frame[pos / 2] = best->code << 4;
            int error[] = {p[0] - best->r, p[1] - best->g, p[2] - best->b};
            if (x + 1 < width) diffuse(p + 3, error, 7);
            if (y + 1 < height) {
                auto below = p + width * 3;
                if (x) diffuse(below - 3, error, 3);
                diffuse(below, error, 5);
                if (x + 1 < width) diffuse(below + 3, error, 1);
            }
        }
        if (y % 40 == 0) delay(1);
    }
}
// A 5:3 image fitted into a 3:5 canvas (or vice versa) scales by 3/5.
// Downsample before dithering, with bilinear weights at pixel centres.
void fitOpposite(uint8_t *rgb, uint8_t *frame, int width, int height) {
    const int w = width * 3 / 5, h = height * 3 / 5;
    for (int y = 0; y < h; ++y) {
        const int sy = (5 * y + 1) / 3, fy = (5 * y + 1) % 3;
        for (int x = 0; x < w; ++x) {
            const int sx = (5 * x + 1) / 3, fx = (5 * x + 1) % 3;
            const auto a = rgb + 3 * (sy * width + sx), b = a + 3 * width;
            for (int c = 0; c < 3; ++c) {
                const int top = a[c] * (3 - fx) + a[c + 3] * fx, bottom = b[c] * (3 - fx) + b[c + 3] * fx;
                rgb[(y * w + x) * 3 + c] = (top * (3 - fy) + bottom * fy + 4) / 9;
            }
        }
        if (y % 40 == 0) delay(1);
    }
    // Output rows are narrower than the RGB source, so packing in place is safe
    // with a separate packed destination at the start of the frame.
    dither(rgb, frame, w, h);
    const int left = (height - w) / 2, top = (width - h) / 2;
    for (int y = h - 1; y >= 0; --y) {
        auto row = frame + ((y + top) * height + left) / 2;
        memmove(row, frame + y * w / 2, w / 2);
        memset(row - left / 2, 0x11, left / 2);
        memset(row + w / 2, 0x11, left / 2);
    }
    memset(frame, 0x11, top * height / 2);
    memset(frame + (top + h) * height / 2, 0x11, top * height / 2);
}
bool drawCrop(const Decoder &decoder, const SmartCrop &crop, uint8_t *frame, PhotoTone tone) {
    const int extent = crop.extent();
    const int w = crop.wide ? 480 : extent, h = crop.wide ? extent : 480;
    const bool region = decoder.regionWidth != 0;
    const int stride = region ? decoder.regionWidth : decoder.width;
    const int width = region ? decoder.regionWidth : (crop.wide ? crop.span : 480);
    const int height = region ? decoder.regionHeight : (crop.wide ? 480 : crop.span);
    const int offset = region ? 0 : crop.start * (crop.wide ? 1 : stride);
    auto rgb = static_cast<uint8_t *>(ps_malloc(w * h * 3));
    if (!rgb) return false;
    resampleCrop(decoder.rgb + 3 * offset, stride, width, height, rgb, w, h);
    applyTone(rgb, w * h, tone);
    dither(rgb, frame, w, h);
    free(rgb);
    const int margin = (800 - extent) / 2;
    if (margin && crop.wide) {
        const int border = margin * w / 2;
        memmove(frame + border, frame, w * h / 2);
        memset(frame, 0x11, border);
        memset(frame + panel::frameSize - border, 0x11, border);
    } else if (margin) {
        for (int y = h - 1; y >= 0; --y) {
            auto row = frame + y * 400;
            memmove(row + margin / 2, frame + y * w / 2, w / 2);
            memset(row, 0x11, margin / 2);
            memset(row + (w + margin) / 2, 0x11, margin / 2);
        }
    }
    return true;
}
} // namespace

bool renderPhoto(const uint8_t *jpeg, size_t size, uint8_t *frame, PhotoTone tone, bool wide,
                 bool *sourceWide, SmartCrop *crop) {
    if (!tone.valid() || !jpeg || !frame || size < 4 || size > maxPhoto || jpeg[0] != 255 || jpeg[1] != 216)
        return false;
    jpg_scale_t scale;
    bool nativeWide;
    if (!jpegScale(jpeg, size, scale, nativeWide)) return false;
    if (sourceWide) *sourceWide = nativeWide;
    const bool opposite = nativeWide != wide;
    const bool cached = crop && crop->valid() && crop->wide == nativeWide;
    Decoder decoder{jpeg, size, nullptr, false, nativeWide ? 800 : 480, nativeWide ? 480 : 800};
    // For a tight AI crop retain native 2x detail without allocating a full
    // 1600x960 RGB buffer. Fall back to the half-scale path if PSRAM is tight.
    if (opposite && cached && scale == JPG_SCALE_2X && crop->span < 480) {
        decoder.rgb = static_cast<uint8_t *>(ps_malloc(960 * crop->span * 2 * 3));
        if (decoder.rgb) {
            scale = JPG_SCALE_NONE;
            decoder.width *= 2;
            decoder.height *= 2;
            decoder.left = nativeWide ? crop->start * 2 : 0;
            decoder.top = nativeWide ? 0 : crop->start * 2;
            decoder.regionWidth = nativeWide ? crop->span * 2 : 960;
            decoder.regionHeight = nativeWide ? 960 : crop->span * 2;
        }
    }
    if (!decoder.rgb) decoder.rgb = static_cast<uint8_t *>(ps_malloc(panel::frameSize * 6));
    if (!decoder.rgb) return false;
    bool ok = esp_jpg_decode(size, scale, readJpeg, readBlock, &decoder) == ESP_OK && decoder.dimensionsOk;
    if (ok) {
        if (crop && !cached) *crop = SmartCrop::local(decoder.rgb, nativeWide);
        if (opposite && crop)
            ok = drawCrop(decoder, *crop, frame, tone);
        else {
            applyTone(decoder.rgb, panel::width * panel::height, tone);
            if (opposite)
                fitOpposite(decoder.rgb, frame, decoder.width, decoder.height);
            else
                dither(decoder.rgb, frame, decoder.width, decoder.height);
        }
    }
    free(decoder.rgb);
    return ok;
}

uint8_t *makeThumbnail(const uint8_t *jpeg, size_t size, size_t &written, bool &wide) {
    written = 0;
    jpg_scale_t scale;
    if (!jpeg || size < 4 || !jpegScale(jpeg, size, scale, wide)) return nullptr;
    const int width = (wide ? panel::height : panel::width) / 2,
              height = (wide ? panel::width : panel::height) / 2;
    constexpr size_t bytes = panel::width * panel::height * 3 / 4;
    scale = scale == JPG_SCALE_NONE ? JPG_SCALE_2X : JPG_SCALE_4X;
    Decoder decoder{jpeg, size, static_cast<uint8_t *>(ps_malloc(bytes)), false, width, height};
    if (!decoder.rgb) return nullptr;
    uint8_t *small = nullptr;
    if (esp_jpg_decode(size, scale, readJpeg, readBlock, &decoder) == ESP_OK && decoder.dimensionsOk) {
        // Decoder writes RGB, the camera encoder's RGB888 input expects BGR.
        for (size_t i = 0; i < bytes; i += 3)
            std::swap(decoder.rgb[i], decoder.rgb[i + 2]);
        if (!fmt2jpg(decoder.rgb, bytes, width, height, PIXFORMAT_RGB888, 77, &small, &written) ||
            written < 4 || small[written - 2] != 0xff || small[written - 1] != 0xd9) {
            free(small);
            small = nullptr;
        }
    }
    free(decoder.rgb);
    return small;
}
