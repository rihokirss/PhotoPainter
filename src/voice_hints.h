#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

// The loop builds a small snapshot, one sidecar at a time. Never cache the
// gallery itself or limit full-text search to the photos sent to Live.
template <class Text> class VoiceHints {
    uint32_t version = 0, selected = 0;
    size_t cursor = 0;
    bool started = false, complete = false;

  public:
    Text json, title;

    bool ready(uint32_t revision, uint32_t current) const {
        return complete && version == revision && selected == current;
    }

    template <class Read>
    void advance(uint32_t revision, uint32_t current, const std::vector<uint32_t> &photos, Read read) {
        if (!started || version != revision || selected != current) {
            version = revision;
            selected = current;
            cursor = 0;
            started = true;
            complete = false;
            json = "[";
            title = "";
        }
        if (complete) return;
        // First the displayed photo, then the most recent 16, skipping duplicates.
        const size_t limit = photos.size() < 16 ? photos.size() : 16;
        while (cursor <= limit) {
            const size_t pos = cursor++;
            const uint32_t id = pos ? photos[photos.size() - pos] : selected;
            if (!id || (pos && id == selected)) continue;
            const auto row = read(id, id == selected, title);
            const bool comma = json.length() > 1;
            if (row.length() && json.length() + comma + row.length() + 1 <= 2400) {
                if (comma) json += ',';
                json += row;
            }
            break;
        }
        if (cursor > limit) {
            json += ']';
            complete = true;
        }
    }
};
