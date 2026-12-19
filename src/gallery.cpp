#include "gallery.h"
#include "photo_search.h"
#include "trash.h"
#include <LittleFS.h>
#include <SD_MMC.h>
#include <algorithm>
#include <mbedtls/sha256.h>

namespace {
const char *folder = "/PainterAI";
String path(uint32_t id) {
    return String(folder) + "/" + String(id) + ".jpg";
}
String trashPath(uint32_t id, uint32_t timestamp) {
    return String(folder) + "/" + trash::name(id, timestamp).c_str();
}
} // namespace

void Gallery::begin(Preferences &prefs) {
    settings = &prefs;
    sequence = prefs.getUInt("sequence", 0);
    frame = static_cast<uint8_t *>(ps_malloc(panel::frameSize));
    SD_MMC.setPins(39, 41, 40, 1, 2, 38);
    card = SD_MMC.begin("/sdcard", true, false, 20000);
    if (card)
        disk = &SD_MMC;
    else if (LittleFS.begin(!prefs.getBool("mounted"))) {
        disk = &LittleFS;
        if (!prefs.getBool("mounted")) prefs.putBool("mounted", true);
    }
    if (disk) {
        if (!disk->exists(folder)) disk->mkdir(folder);
        File directory = disk->open(folder);
        if (!directory || !directory.isDirectory())
            disk = nullptr;
        else {
            for (File file = directory.openNextFile(); file; file = directory.openNextFile()) {
                uint32_t id, timestamp;
                if (!file.isDirectory() && trash::parse(file.name(), id, timestamp)) {
                    removed[id] = timestamp;
                    sequence = std::max(sequence, id);
                    continue;
                }
                id = strtoul(file.name(), nullptr, 10);
                if (!id || path(id) != file.path() || file.isDirectory() || file.size() > maxPhoto) continue;
                photos.push_back(id);
                sequence = std::max(sequence, id);
            }
            std::sort(photos.begin(), photos.end());
        }
    }
    catalog.begin(disk);
    if (prefs.getBytesLength("room") == sizeof(room)) prefs.getBytes("room", &room, sizeof(room));
    flipped = prefs.getBool("flip");
    landscape = prefs.getBool("wide");
    // A logical frame hash from the previous landscape mapping can match
    // even when the panel is upside down. Redraw only on the next request.
    if (!prefs.getBool("wideV2")) {
        if (landscape && prefs.isKey("displayed")) prefs.remove("displayed");
        prefs.putBool("wideV2", true);
    }
    // V1 stored the same three sliders without the processing switch.
    colors = {};
    const bool v2 = prefs.getBytesLength("toneV2") == sizeof(colors);
    const char *key = v2 ? "toneV2" : "toneV1";
    const size_t bytes = v2 ? sizeof(colors) : 3;
    if (prefs.getBytesLength(key) != bytes || prefs.getBytes(key, &colors, bytes) != bytes || !colors.valid()) {
        const int legacy = prefs.getInt("brightness", 0);
        colors = defaultPhotoTone;
        colors.brightness = int8_t(constrain(legacy, -20, 24));
    }
    current = prefs.getUInt("current", 0);
    comparison = static_cast<DitherMode>(prefs.getUChar("ditherTest", 0));
    if (!exists(current))
        current = 0;
    else if (prefs.isKey("current")) {
        if (prefs.getBytesLength("displayed") == sizeof(displayed)) {
            known = prefs.getBytes("displayed", displayed, sizeof(displayed)) == sizeof(displayed);
        } else if (!landscape && !prefs.getBool("hashV1")) {
            // Migrate a previously displayed photo without pulsing the panel.
            const uint8_t *jpeg;
            size_t size;
            if (read(current, jpeg, size)) {
                known = prepare(jpeg, size, current, landscape);
                release(jpeg);
                if (known) {
                    memcpy(displayed, candidate, sizeof(displayed));
                    prefs.putBytes("displayed", displayed, sizeof(displayed));
                }
            }
        }
    }
    if (room.valid == roomWithPhoto && !loadRoomHeader()) room.valid = roomIllustrated;
    if (!prefs.getBool("hashV1")) prefs.putBool("hashV1", true);
    Serial.printf("Gallery: %s, %u files\n", card ? "SD" : "flash", photos.size());
}

bool Gallery::writable() const {
    return disk && frame;
}

bool Gallery::exists(uint32_t id) const {
    return id && std::binary_search(photos.begin(), photos.end(), id);
}

bool Gallery::remove(uint32_t id) {
    std::lock_guard<std::mutex> guard(dataLock);
    const uint32_t now = time(nullptr);
    if (!disk || id == current || !exists(id) || removed.count(id) || !trash::validTime(now)) return false;
    if (!disk->rename(path(id), trashPath(id, now))) return false;
    removed[id] = now;
    ++version;
    photos.erase(std::lower_bound(photos.begin(), photos.end(), id));
    return true;
}

bool Gallery::restore(uint32_t id) {
    std::lock_guard<std::mutex> guard(dataLock);
    auto it = removed.find(id);
    if (!disk || it == removed.end() || disk->exists(path(id)) ||
        !disk->rename(trashPath(id, it->second), path(id)))
        return false;
    removed.erase(it);
    photos.insert(std::lower_bound(photos.begin(), photos.end(), id), id);
    ++version;
    return true;
}

bool Gallery::purgeExpired() {
    std::lock_guard<std::mutex> guard(dataLock);
    const uint32_t now = time(nullptr);
    bool changed = false;
    for (auto it = removed.begin(); it != removed.end();) {
        const auto id = it->first;
        if (!trash::expired(it->second, now) || id == current || disk->exists(path(id)) ||
            !disk->remove(trashPath(id, it->second))) {
            ++it;
            continue;
        }
        catalog.erase(id);
        it = removed.erase(it);
        ++version;
        changed = true;
    }
    return changed;
}

bool Gallery::setFocus(uint32_t id, int start, bool &redraw) {
    std::lock_guard<std::mutex> guard(dataLock);
    if (!exists(id) || (start != -1 && !SmartCrop::validStart(start))) return false;
    auto row = catalog.get(id);
    if (!row.crop.valid()) return false;
    redraw = current == id && (room.valid == roomWithPhoto || (!room.valid && landscape != row.crop.wide));
    if (row.crop.manual == start) return true;
    row.crop.manual = start;
    if (!catalog.save(id, row)) return false;
    ++version;
    return true;
}

bool Gallery::favorite(uint32_t id, bool value) {
    std::lock_guard<std::mutex> guard(dataLock);
    if (!exists(id)) return false;
    bool readable;
    auto row = catalog.get(id, &readable);
    if (!readable) return false;
    if (row.favorite == value) return true;
    row.favorite = value;
    if (!catalog.save(id, row)) return false;
    ++version;
    return true;
}

// Caller holds dataLock. Read sidecars only for an active favorites plan,
// once per catalog revision, never once per timer tick.
void Gallery::loadFavorites() const {
    if (favoritesVersion == revision()) return;
    favorites.clear();
    for (auto id : photos)
        if (catalog.get(id).favorite) favorites.push_back(id);
    favoritesVersion = revision();
}

bool Gallery::canSlide(bool favoritesOnly) const {
    std::lock_guard<std::mutex> guard(dataLock);
    if (room.valid) return false;
    if (!favoritesOnly) return photos.size() > 1;
    loadFavorites();
    return favorites.size() > 1 || (!favorites.empty() && favorites.front() != current);
}

uint32_t Gallery::slide(bool favoritesOnly, slideshow::Round *round) const {
    std::lock_guard<std::mutex> guard(dataLock);
    if (!favoritesOnly) return step(1);
    loadFavorites();
    if (round) return round->next(favorites, current, esp_random());
    if (favorites.empty()) return 0;
    auto it = std::upper_bound(favorites.begin(), favorites.end(), current);
    return it == favorites.end() ? favorites.front() : *it;
}

uint32_t Gallery::surprise() const {
    std::lock_guard<std::mutex> guard(dataLock);
    return slideshow::surprise(photos, current, esp_random());
}

bool Gallery::canReplace() const {
    std::lock_guard<std::mutex> guard(dataLock);
    return !room.valid && current && photos.size() > 1 && exists(current);
}

size_t Gallery::trashCount() const {
    std::lock_guard<std::mutex> guard(dataLock);
    return removed.size();
}

void Gallery::listTrash(JsonArray ids, uint32_t before) const {
    std::lock_guard<std::mutex> guard(dataLock);
    auto it = removed.lower_bound(before);
    while (it != removed.begin() && ids.size() < 12)
        ids.add((--it)->first);
}

uint32_t Gallery::removedAt(uint32_t id) const {
    std::lock_guard<std::mutex> guard(dataLock);
    auto it = removed.find(id);
    return it == removed.end() ? 0 : it->second;
}

uint32_t Gallery::step(int direction) const {
    if (photos.empty()) return 0;
    if (!current) return direction > 0 ? photos.front() : photos.back();
    auto at = std::lower_bound(photos.begin(), photos.end(), current);
    if (direction > 0) return at + 1 == photos.end() ? photos.front() : *(at + 1);
    return at == photos.begin() ? photos.back() : *(at - 1);
}

bool Gallery::hasSpace(size_t bytes) const {
    if (!writable()) return false;
    const auto freeBytes =
        card ? SD_MMC.totalBytes() - SD_MMC.usedBytes() : LittleFS.totalBytes() - LittleFS.usedBytes();
    return freeBytes >= bytes + 4096;
}

// Keep status packets bounded. The last ID is a cursor for older photos.
size_t Gallery::list(JsonArray ids, uint32_t before) const {
    std::lock_guard<std::mutex> guard(dataLock);
    auto it = std::lower_bound(photos.begin(), photos.end(), before);
    while (it != photos.begin() && ids.size() < 12)
        ids.add(*--it);
    return photos.size();
}

RoomSample Gallery::climate() const {
    std::lock_guard<std::mutex> guard(dataLock);
    return room;
}

// The main loop owns the decoder and scratch frame. The HTTP task only
// reads a published header, so preview requests never compete with decoding.
bool Gallery::loadRoomHeader() {
    if (!frame || !exists(current)) return false;
    if (!roomHeader) roomHeader = static_cast<uint8_t *>(ps_malloc(roomHeaderBytes + roomSideBytes));
    if (!roomHeader) return false;
    const uint8_t *jpeg;
    size_t size;
    if (!read(current, jpeg, size)) return false;
    const auto crop = catalog.get(current).crop;
    bool fromLandscape = false;
    bool ok = renderPhoto(jpeg, size, frame, colors, false, &fromLandscape);
    if (ok) {
        cropRoomHeader(roomHeader, frame, fromLandscape, crop);
        ok = renderPhoto(jpeg, size, frame, colors, true);
    }
    release(jpeg);
    if (ok) cropRoomSide(roomHeader + roomHeaderBytes, frame, fromLandscape, crop);
    return ok;
}

bool Gallery::refocusRoom(uint32_t id) {
    const auto sample = climate();
    if (id != current || !roomHeader || sample.valid != roomWithPhoto) return false;
    const auto crop = catalog.get(id).crop;
    if (!crop.valid()) return false;
    // Only the strip along the source's long axis changes. Keep the published
    // preview and the original measurement intact until the panel confirms.
    const uint8_t *jpeg;
    size_t size;
    if (!read(id, jpeg, size)) return false;
    bool wide = false;
    bool ok = renderPhoto(jpeg, size, frame, colors, crop.wide, &wide);
    release(jpeg);
    if (!ok || wide != crop.wide) return false;
    const auto bytes = wide ? roomSideBytes : roomHeaderBytes;
    auto strip = static_cast<uint8_t *>(ps_malloc(bytes));
    if (!strip) return false;
    if (wide)
        cropRoomSide(strip, frame, wide, crop);
    else
        cropRoomHeader(strip, frame, wide, crop);
    if (wide == landscape) {
        drawRoom(frame, sample, strip, wide);
        ok = hashFrame() && refresh(id, false, &sample);
    }
    if (ok) {
        std::lock_guard<std::mutex> guard(dataLock);
        memcpy(roomHeader + (wide ? roomHeaderBytes : 0), strip, bytes);
        if (wide == landscape) ++roomRevision;
    }
    free(strip);
    return ok;
}

const uint8_t *Gallery::art(const RoomSample &sample, bool wide) const {
    return sample.valid == roomWithPhoto && roomHeader ? roomHeader + (wide ? roomHeaderBytes : 0) : nullptr;
}

uint8_t *Gallery::climateBmp() const {
    std::lock_guard<std::mutex> guard(dataLock);
    if (!room.valid) return nullptr;
    return makeRoomBmp(room, art(room, landscape), landscape);
}

bool Gallery::showClimate(const RoomSample &sample, bool rotate) {
    if (!frame || !sample.valid) return false;
    RoomSample next = sample;
    // Keep an already displayed snapshot intact when rotating. For a new
    // reading the current photo is the one the user just saw, regardless of age.
    if (!rotate) {
        const bool cached = climate().valid == roomWithPhoto;
        next.valid = (cached || loadRoomHeader()) ? roomWithPhoto : roomIllustrated;
    }
    drawRoom(frame, next, art(next, landscape), landscape);
    return hashFrame() && refresh(current, rotate, &next);
}

bool Gallery::orient(bool wide) {
    if (wide == landscape) return true;
    const auto sample = climate();
    if (!sample.valid && !current) {
        if (!settings->putBool("wide", wide)) return false;
        landscape = wide;
        return true;
    }
    if (!frame) return false;
    if (sample.valid)
        drawRoom(frame, sample, art(sample, wide), wide);
    else {
        const uint8_t *jpeg;
        size_t size;
        if (!read(current, jpeg, size)) return false;
        const bool ok = prepare(jpeg, size, current, wide);
        release(jpeg);
        if (!ok) return false;
    }
    return (!sample.valid || hashFrame()) &&
           refresh(current, false, sample.valid ? &sample : nullptr, Update::Orientation);
}

bool Gallery::read(uint32_t id, const uint8_t *&data, size_t &length) const {
    if (!id || !disk) return false;
    const auto timestamp = removedAt(id);
    const String source = timestamp ? trashPath(id, timestamp) : path(id);
    if (!disk->exists(source)) return false;
    File file = disk->open(source);
    length = file.size();
    if (!file || length < 4 || length > maxPhoto) return false;
    auto buffer = static_cast<uint8_t *>(ps_malloc(length));
    if (!buffer || file.read(buffer, length) != length) {
        free(buffer);
        return false;
    }
    data = buffer;
    return true;
}

void Gallery::release(const uint8_t *data) const {
    free(const_cast<uint8_t *>(data));
}

bool Gallery::prepare(const uint8_t *jpeg, size_t length, uint32_t id, bool wide, SmartCrop *initial) {
    auto info = id ? catalog.get(id) : PhotoDetails{};
    const bool cached = info.crop.valid();
    if (!renderPhoto(jpeg, length, frame, colors, wide, nullptr, &info.crop)) return false;
    if (initial) *initial = info.crop;
    if (id && !cached && catalog.save(id, info)) ++version;
    return hashFrame();
}

bool Gallery::hashFrame() {
    return mbedtls_sha256_ret(frame, panel::frameSize, candidate, 0) == 0;
}

bool Gallery::unchanged() const {
    return known && memcmp(displayed, candidate, sizeof(displayed)) == 0;
}

bool Gallery::refresh(uint32_t id, bool rotate, const RoomSample *sample, Update update, DitherMode mode) {
    const bool wide = landscape != (update == Update::Orientation);
    const uint32_t started = millis();
    if (rotate || update == Update::Orientation || !unchanged()) {
        // Persist an unknown display state if power fails during a waveform.
        known = false;
        if (settings->isKey("displayed")) settings->remove("displayed");
        if (!panel::display(frame, flipped != rotate, wide)) return false;
        memcpy(displayed, candidate, sizeof(displayed));
        settings->putBytes("displayed", displayed, sizeof(displayed));
        known = true;
    } else
        Serial.println("Display skipped: identical pixels");
    if (comparison != mode) {
        comparison = mode;
        if (!settings->putUChar("ditherTest", static_cast<uint8_t>(mode))) return false;
    }
    if (rotate) {
        flipped = !flipped;
        settings->putBool("flip", flipped);
    }
    {
        std::lock_guard<std::mutex> guard(dataLock);
        if (update == Update::Orientation) {
            landscape = wide;
            if (!settings->putBool("wide", wide)) return false;
        }
        if (sample) {
            room = *sample;
            settings->putBytes("room", &room, sizeof(room));
        } else if (room.valid) {
            room = {};
            settings->remove("room");
        }
    }
    if (!settings->putUInt("current", id)) return false;
    current = id;
    Serial.printf("Display OK id=%u %u ms\n", id, millis() - started);
    return true;
}

bool Gallery::adjust(PhotoTone value) {
    if (!value.valid() || climate().valid) return false;
    const auto previous = colors;
    colors = value;
    if (!show(current)) {
        colors = previous;
        return false;
    }
    return settings->putBytes("toneV2", &colors, sizeof(colors)) == sizeof(colors);
}

bool Gallery::compareDithering(uint32_t id, DitherMode mode) {
    if (!frame || !id || current != id || climate().valid) return false;
    const uint8_t *jpeg;
    size_t size;
    if (!read(id, jpeg, size)) return false;
    auto crop = catalog.get(id).crop;
    const bool rendered = renderPhoto(jpeg, size, frame, colors, landscape, nullptr, &crop, mode);
    release(jpeg);
    return rendered && hashFrame() && refresh(id, false, nullptr, Update::Normal, mode);
}

bool Gallery::show(uint32_t id, bool rotate) {
    const uint8_t *jpeg;
    size_t size;
    if (!exists(id) || !read(id, jpeg, size)) return false;
    bool valid = prepare(jpeg, size, id, landscape);
    release(jpeg);
    return valid && refresh(id, rotate);
}

bool Gallery::add(const uint8_t *jpeg, size_t length, uint32_t &storedId) {
    storedId = 0;
    PhotoDetails info;
    if (!writable() || !prepare(jpeg, length, 0, landscape, &info.crop)) return false;
    if (unchanged()) {
        Serial.println("Upload skipped: identical pixels");
        return true;
    }
    if (!hasSpace(length)) return false;
    const String temp = String(folder) + "/upload.tmp";
    const uint32_t id = sequence + 1;
    if (!id || disk->exists(path(id))) return false;
    File file = disk->open(temp, FILE_WRITE);
    if (!file) return false;
    const size_t written = file.write(jpeg, length);
    file.close();
    if (written != length || !disk->rename(temp, path(id))) {
        disk->remove(temp);
        return false;
    }
    catalog.save(id, info);
    storedId = id;
    sequence = id;
    settings->putUInt("sequence", sequence);
    {
        std::lock_guard<std::mutex> guard(dataLock);
        photos.push_back(id);
        ++version;
    }
    return refresh(id, false);
}

bool Gallery::describe(uint32_t id, const PhotoDetails &details) {
    std::lock_guard<std::mutex> guard(dataLock);
    if (!exists(id)) return false;
    auto merged = details;
    const auto old = catalog.get(id);
    merged.favorite = old.favorite;
    if (!merged.crop.valid()) merged.crop = old.crop;
    if (merged.crop.wide == old.crop.wide) merged.crop.manual = old.crop.manual;
    if (!catalog.save(id, merged)) return false;
    ++version;
    return true;
}

// The job gate excludes mutations throughout a voice session. Search all
// pages locally; on equal scores prefer the most recently added photo.
uint32_t Gallery::findPhoto(const String &query) const {
    const auto wanted = photoSearch::normalize(query.c_str());
    uint32_t match = 0;
    int best = 0;
    for (auto it = photos.rbegin(); it != photos.rend(); ++it) {
        const auto info = catalog.get(*it);
        int score = photoSearch::score(wanted, info.title.c_str(), info.tags.c_str());
        if (score > best) {
            best = score;
            match = *it;
        }
        if (best == 10000) break;
    }
    return match;
}

void Gallery::warmVoiceHints() {
    // Only the main loop touches hints. HTTP changes photos/version under
    // dataLock. A change between warm-up steps restarts the snapshot.
    if (hints.ready(revision(), current)) return;
    std::lock_guard<std::mutex> guard(dataLock);
    hints.advance(revision(), current, photos, [this](uint32_t id, bool selected, String &title) {
        const auto row = catalog.get(id);
        if (selected) title = row.title;
        String json;
        if (row.empty()) return json;
        StaticJsonDocument<1024> doc;
        doc["title"] = row.title;
        doc["tags"] = row.tags;
        if (selected) doc["current"] = true;
        serializeJson(doc, json);
        return json;
    });
}

const VoiceHints<String> &Gallery::voiceHints() {
    // The voice job owns busy, so the snapshot cannot change from here
    // until the session closes. Finish pending reads on an early KEY press.
    while (!hints.ready(revision(), current))
        warmVoiceHints();
    return hints;
}
