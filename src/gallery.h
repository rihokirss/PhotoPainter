#pragma once
#include "photo.h"
#include "slideshow.h"
#include "catalog.h"
#include "voice_hints.h"
#include <atomic>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <vector>
#include <map>
#include <mutex>
#include "room.h"

class Gallery {
  public:
    void begin(Preferences &prefs);
    bool hasCard() const { return card; }
    bool writable() const;
    uint32_t step(int direction) const;
    uint32_t selected() const { return current; }
    bool exists(uint32_t id) const;
    bool remove(uint32_t id);
    bool restore(uint32_t id);
    bool purgeExpired();
    size_t trashCount() const;
    void listTrash(JsonArray ids, uint32_t before) const;
    uint32_t removedAt(uint32_t id) const;
    bool setFocus(uint32_t id, int start, bool &redraw);
    bool favorite(uint32_t id, bool value);
    bool canReplace() const;
    size_t list(JsonArray ids, uint32_t before = UINT32_MAX) const;
    bool hasSpace(size_t bytes) const;
    PhotoDetails details(uint32_t id) const { return catalog.get(id); }
    bool describe(uint32_t id, const PhotoDetails &details);
    uint32_t revision() const { return version.load(); }
    uint32_t findPhoto(const String &query) const;
    void warmVoiceHints();
    const VoiceHints<String> &voiceHints();
    RoomSample climate() const;
    uint8_t *climateBmp() const;
    bool isWide() const { return landscape; }
    bool orient(bool wide);
    bool canSlide(bool favoritesOnly) const;
    uint32_t slide(bool favoritesOnly, slideshow::Round *round) const;
    uint32_t surprise() const;
    bool showClimate(const RoomSample &sample, bool rotate = false);
    bool refocusRoom(uint32_t id);
    uint32_t climateRevision() const { return roomRevision; }
    bool show(uint32_t id, bool rotate = false);
    bool compareDithering(uint32_t id, DitherMode mode);
    DitherMode comparisonMode() const { return comparison; }
    bool add(const uint8_t *jpeg, size_t length, uint32_t &storedId);
    bool read(uint32_t id, const uint8_t *&data, size_t &length) const;
    void release(const uint8_t *data) const;
    bool flipped = false;
    PhotoTone tone() const { return colors; }
    bool adjust(PhotoTone value);

  private:
    Preferences *settings;
    fs::FS *disk = nullptr;
    Catalog catalog;
    VoiceHints<String> hints;
    std::atomic<uint32_t> version{0};
    PhotoTone colors{};
    bool card = false;
    uint8_t *frame = nullptr;
    uint32_t current = 0;
    uint32_t sequence = 0;
    uint8_t displayed[32]{};
    uint8_t candidate[32]{};
    bool known = false;
    DitherMode comparison = DitherMode::Photo;
    bool landscape = false;
    std::vector<uint32_t> photos;
    mutable std::vector<uint32_t> favorites;
    mutable uint32_t favoritesVersion = UINT32_MAX;
    void loadFavorites() const;
    std::map<uint32_t, uint32_t> removed;
    bool prepare(const uint8_t *jpeg, size_t length, uint32_t id, bool wide, SmartCrop *initial = nullptr);
    bool unchanged() const;
    enum class Update { Normal, Orientation };
    bool refresh(uint32_t id, bool rotate, const RoomSample *sample = nullptr, Update update = Update::Normal,
                 DitherMode mode = DitherMode::Photo);
    bool hashFrame();
    const uint8_t *art(const RoomSample &sample, bool wide) const;
    mutable std::mutex dataLock;
    RoomSample room{};
    uint32_t roomRevision = 0;
    uint8_t *roomHeader = nullptr;
    bool loadRoomHeader();
};
