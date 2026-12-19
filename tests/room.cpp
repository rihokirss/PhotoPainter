#include "room.h"
#include "slideshow.h"
#include <cassert>
#include <vector>

asm(".section .rodata\n.global _binary_assets_room_bin_start\n_binary_assets_room_bin_start:\n.incbin "
    "\"assets/room.bin\"\n.text\n");

int main() {
    assert(panel::sourcePixel(0, 0, true, false) == 800 * 480 - 1);
    assert(panel::sourcePixel(799, 479, true, false) == 0);
    assert(panel::sourcePixel(0, 0, true, true) == 0);
    assert(panel::sourcePixel(799, 479, true, true) == 800 * 480 - 1);
    assert(panel::sourcePixel(0, 0, false, false) == 479);
    assert(panel::sourcePixel(0, 0, false, true) == 799 * 480);
    static_assert(sizeof(RoomSample) == 37, "Keep old snapshots readable");
    auto sample = sampleRoom(23.4f, 47.0f);
    assert(sample.valid == roomIllustrated);
    assert(!strcmp(sample.temperature, "23,4@C") && !strcmp(sample.humidity, "47%"));
    const size_t stride = panel::width / 2;
    std::vector<uint8_t> panelImage(panel::frameSize), original(panel::frameSize);
    std::vector<uint8_t> photo(panel::frameSize, 0x55), header(roomHeaderBytes + 1, 0xee);
    memset(photo.data() + 140 * stride, 0x23, stride);
    const auto before = photo;
    cropRoomHeader(header.data(), photo.data(), false, {});
    assert(photo == before && header.back() == 0xee);
    assert(!memcmp(header.data(), photo.data() + 140 * stride, stride));
    assert(header[roomHeaderBytes - 1] == 0x11);
    assert(header[roomHeaderBytes - stride / 2] == 0x55);
    drawRoom(original.data(), sample);
    sample.valid = roomWithPhoto;
    drawRoom(panelImage.data(), sample, header.data());
    assert(!memcmp(header.data(), panelImage.data(), roomHeaderBytes));
    assert(!memcmp(original.data() + roomHeaderBytes, panelImage.data() + roomHeaderBytes,
                   panel::frameSize - roomHeaderBytes));
    auto bmp = makeRoomBmp(sample, header.data());
    assert(bmp && !memcmp(bmp + 118, panelImage.data(), panel::frameSize));
    free(bmp);
    // The automatic and manual focus windows use the original photo's long axis.
    for (int y = 0; y < panel::height; ++y)
        memset(photo.data() + y * stride, y % 251, stride);
    auto crop = SmartCrop::point(270, false);
    for (int start : {-1, 0, 251, 512}) {
        crop.manual = start;
        cropRoomHeader(header.data(), photo.data(), false, crop);
        const int first = (start < 0 ? 72 : start) + 6;
        for (int y = 0; y < roomHeaderRows; ++y)
            assert(header[y * stride + stride / 2] == (first + y) % 251);
        assert(header.back() == 0xee);
        drawRoom(panelImage.data(), sample, header.data());
        assert(!memcmp(original.data() + roomHeaderBytes, panelImage.data() + roomHeaderBytes,
                       panel::frameSize - roomHeaderBytes));
    }
    cropRoomHeader(header.data(), photo.data(), true, crop);
    assert(header[0] == 262 % 251); // Opposite orientation already fits the full width.
    std::vector<uint8_t> side(roomSideBytes + 1, 0xee);
    for (int i = 0; i < int(panel::frameSize); ++i)
        photo[i] = uint8_t(((i * 2 % 7) << 4) | ((i * 2 + 1) % 7));
    crop.wide = true;
    for (int start : {-1, 0, 1, 251, 511, 512}) {
        crop.manual = start;
        cropRoomSide(side.data(), photo.data(), true, crop);
        for (int y = 0; y < panel::width; ++y)
            for (int x = 0; x < roomSideWidth; ++x) {
                const int code = side[(y * roomSideWidth + x) / 2] >> ((1 - x % 2) * 4);
                assert((code & 15) == (y * 800 + (start < 0 ? 72 : start) + x) % 7);
            }
        assert(side.back() == 0xee);
    }
    cropRoomSide(side.data(), photo.data(), false, crop);
    assert(!memcmp(side.data(), photo.data() + 256 / 2, roomSideWidth / 2));
    assert(slideshow::valid(0) && slideshow::valid(3) && slideshow::valid(1440));
    assert(!slideshow::valid(1) && !slideshow::valid(1441) && !slideshow::valid(UINT32_MAX));
    assert(slideshow::remaining(3, UINT32_MAX - 99, 100) == 179800);
    assert(slideshow::remaining(3, 0, 180001) == 0);
    const auto next = sampleRoom(-12.4f, 100.0f);
    header.resize(roomSideBytes, 0x55);
    for (bool wide : {false, true}) {
        drawRoom(original.data(), sample, header.data(), wide);
        drawRoom(panelImage.data(), next, header.data(), wide);
        auto preview = makeRoomBmp(next, header.data(), wide);
        int32_t w, h;
        memcpy(&w, preview + 18, 4);
        memcpy(&h, preview + 22, 4);
        assert(w == (wide ? 800 : 480) && h == (wide ? -480 : -800));
        assert(!memcmp(preview + 118, panelImage.data(), panel::frameSize));
        free(preview);
        for (bool flipped : {false, true}) {
            std::vector<bool> seen(panel::frameSize * 2);
            int differences = 0;
            for (int y = 0; y < 480; ++y)
                for (int x = 0; x < 800; ++x) {
                    size_t px = panel::sourcePixel(x, y, wide, flipped);
                    assert(px < seen.size() && !seen[px]);
                    seen[px] = true;
                    if (original[px / 2] != panelImage[px / 2]) {
                        assert(wide ? px % 800 >= roomSideWidth : px / 480 >= roomHeaderRows);
                        ++differences;
                    }
                }
            assert(differences > 100);
        }
    }
    puts("Room snapshot, photo crop, unchanged readings and BMP preview passed");
}
