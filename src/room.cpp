#include "room.h"
#include <time.h>

extern const uint8_t artwork[] asm("_binary_assets_room_bin_start");

namespace {
// Palette and glyph order match tools/room.cjs.
struct Tile {
    const uint8_t *p;
    int width() const { return p[0] | p[1] << 8; }
    int height() const { return p[2] | p[3] << 8; }
    Tile next() const { return {p + 6 + (p[4] | p[5] << 8)}; }
    void paint(uint8_t *frame, int ox, int oy, bool wide) const {
        const int stride = wide ? panel::height : panel::width;
        const int rows = wide ? panel::width : panel::height;
        if (wide) {
            ox += 304;
            oy -= 296;
        }
        const auto end = next().p;
        int x = 0, y = 0;
        for (auto run = p + 6; run < end; ++run) {
            uint8_t color = *run >> 5;
            for (int i = 0; i <= (*run & 31); ++i) {
                if (color != 7 && unsigned(x + ox) < unsigned(stride) && unsigned(y + oy) < unsigned(rows)) {
                    const int pos = (oy + y) * stride + ox + x;
                    uint8_t &v = frame[pos / 2];
                    v = pos & 1 ? (v & 240) | color : (v & 15) | (color << 4);
                }
                if (++x == width()) {
                    x = 0;
                    ++y;
                }
            }
        }
    }
};

void centered(uint8_t *frame, const char *text, int y, bool wide, bool small = false) {
    constexpr char chars[] = "0123456789-,.%@C: ";
    Tile glyphs[sizeof(chars) - 1];
    Tile t = Tile{artwork}.next();
    if (small)
        for (size_t i = 0; i < sizeof(chars) - 1; ++i)
            t = t.next();
    for (auto &glyph : glyphs) {
        glyph = t;
        t = t.next();
    }
    int width = 0;
    for (int pass = 0; pass < 2; ++pass) {
        int x = (panel::width - width) / 2;
        for (auto p = text; *p; ++p) {
            auto letter = strchr(chars, *p);
            if (!letter) continue;
            Tile glyph = glyphs[letter - chars];
            if (pass)
                glyph.paint(frame, x, y, wide);
            else
                width += glyph.width();
            x += glyph.width();
        }
    }
}
} // namespace

RoomSample sampleRoom(float temperature, float humidity) {
    RoomSample sample{};
    sample.valid = roomIllustrated;
    snprintf(sample.temperature, sizeof(sample.temperature), "%.1f@C", temperature);
    if (char *dot = strchr(sample.temperature, '.')) *dot = ',';
    snprintf(sample.humidity, sizeof(sample.humidity), "%d%%", constrain(int(roundf(humidity)), 0, 100));
    time_t now = time(nullptr);
    if (now >= 1700000000) {
        struct tm local;
        localtime_r(&now, &local);
        strftime(sample.date, sizeof(sample.date), "%d.%m.%Y   %H:%M", &local);
    }
    return sample;
}

void cropRoomHeader(uint8_t *header, const uint8_t *photo, bool fromLandscape, const SmartCrop &crop) {
    // Keep the centre of the 288-row focus window, trimming six rows per edge.
    // A fitted landscape already spans the whole strip. Never crop it twice.
    int firstRow = 140; // Original fallback for portraits without focus metadata.
    if (fromLandscape)
        firstRow = (panel::height - roomHeaderRows) / 2;
    else if (crop.valid() && !crop.wide)
        firstRow = crop.focusStart() + (SmartCrop::window - roomHeaderRows) / 2;
    memmove(header, photo + firstRow * panel::width / 2, roomHeaderBytes);
    // A shallow arc leaves clear space above the temperature label.
    for (int x = 0; x < panel::width; ++x) {
        const int dx = x - panel::width / 2;
        const int inset = 24 * dx * dx / (panel::width * panel::width / 4);
        for (int y = roomHeaderRows - inset; y < roomHeaderRows; ++y) {
            uint8_t &v = header[(y * panel::width + x) / 2];
            v = x & 1 ? (v & 0xf0) | 1 : (v & 0x0f) | 0x10;
        }
    }
}

void cropRoomSide(uint8_t *side, const uint8_t *photo, bool fromLandscape, const SmartCrop &crop) {
    static_assert(roomSideWidth == SmartCrop::window, "Match the portrait focus window");
    const int left = fromLandscape && crop.valid() && crop.wide ? crop.focusStart()
                                                               : (panel::height - roomSideWidth) / 2;
    for (int y = 0; y < panel::width; ++y) {
        const auto src = photo + y * panel::height / 2 + left / 2;
        auto dest = side + y * roomSideWidth / 2;
        if (left % 2 == 0)
            memcpy(dest, src, roomSideWidth / 2);
        else
            // Odd starting columns straddle packed four-bit ink pairs.
            for (int i = 0; i < roomSideWidth / 2; ++i)
                dest[i] = uint8_t((src[i] << 4) | (src[i + 1] >> 4));
    }
}

void drawRoom(uint8_t *frame, const RoomSample &sample, const uint8_t *header, bool wide) {
    memset(frame, 0x11, panel::frameSize);
    Tile{artwork}.paint(frame, 0, 0, wide);
    if (header && wide) {
        for (int y = 0; y < panel::width; ++y)
            memcpy(frame + y * panel::height / 2, header + y * roomSideWidth / 2, roomSideWidth / 2);
    } else if (header)
        memcpy(frame, header, roomHeaderBytes);
    centered(frame, sample.temperature, 348, wide);
    centered(frame, sample.humidity, 570, wide);
    centered(frame, sample.date, 732, wide, true);
}

uint8_t *makeRoomBmp(const RoomSample &sample, const uint8_t *header, bool wide) {
    // A top-down 4 bit BMP can use the exact same pixels as the panel.
    auto data = static_cast<uint8_t *>(ps_calloc(roomBmpSize, 1));
    if (!data) return nullptr;
    auto put = [data](int offset, uint32_t n) { memcpy(data + offset, &n, 4); };
    data[0] = 'B';
    data[1] = 'M';
    put(2, roomBmpSize);
    put(10, 118);
    put(14, 40);
    put(18, wide ? panel::height : panel::width);
    put(22, wide ? -panel::width : -panel::height);
    data[26] = 1;
    data[28] = 4;
    put(34, panel::frameSize);
    const uint32_t inks[] = {0x15161b, 0xfffef9, 0xffd337, 0xd13730, 0, 0x224eae, 0x197c54};
    memcpy(data + 54, inks, sizeof(inks));
    drawRoom(data + 118, sample, header, wide);
    return data;
}
