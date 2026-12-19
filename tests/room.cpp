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
    cropRoomHeader(header.data(), photo.data());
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
