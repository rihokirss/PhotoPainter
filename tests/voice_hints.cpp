#include "voice_hints.h"
#include <cassert>
#include <cstdio>
#include <string>

int main() {
    VoiceHints<std::string> cache;
    unsigned reads = 0;
    std::string name = "forest";
    auto row = [&](uint32_t id, bool selected, std::string &title) {
        ++reads;
        if (selected) title = name;
        return id == 2 ? std::string{} : std::to_string(id);
    };
    cache.advance(0, 0, {}, row);
    assert(cache.ready(0, 0) && cache.json == "[]" && !reads);
    std::vector<uint32_t> photos{1, 2, 3};
    auto warm = [&](uint32_t version, uint32_t selected) {
        for (int n = 0; n < 18 && !cache.ready(version, selected); ++n)
            cache.advance(version, selected, photos, row);
        assert(cache.ready(version, selected));
    };
    cache.advance(1, 1, photos, row);
    assert(!cache.ready(1, 1) && reads == 1);
    warm(1, 1);
    assert(cache.json == "[1,3]" && cache.title == "forest" && reads == 3);
    cache.advance(1, 1, photos, row);
    assert(reads == 3); // Repeated sessions never access the card.

    name = "manual edit";
    warm(2, 1);
    assert(cache.title == name && reads == 6);
    warm(2, 3);
    assert(cache.json == "[3,1]" && reads == 9);
    cache.advance(3, 3, photos, row);
    photos.pop_back(); // A deletion invalidates even a partially built snapshot.
    warm(4, 1);
    assert(cache.json == "[1]");
    photos.push_back(3);
    warm(5, 0);
    assert(cache.json == "[3,1]" && cache.title.empty());

    for (unsigned i = 4; i <= 30; ++i)
        photos.push_back(i);
    reads = 0;
    warm(6, 1);
    assert(reads == 17 && cache.json == "[1,30,29,28,27,26,25,24,23,22,21,20,19,18,17,16,15]");
    for (int n = 0; n < 17; ++n)
        cache.advance(7, 1, photos, [](uint32_t, bool, std::string &) { return std::string(400, '1'); });
    assert(cache.ready(7, 1) && cache.json.size() == 2006 && cache.json.back() == ']');
    puts("Voice cache warm-up, edits, selection, deletion, restore and bounds passed");
}
