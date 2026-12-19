#include "catalog.h"

namespace {
String fileName(uint32_t id) {
    return String("/PainterAI/") + id + ".json";
}

bool readFields(JsonObjectConst row, PhotoDetails &out) {
    if (!row["title"].is<const char *>() || !row["tags"].is<const char *>()) return false;
    String title = row["title"].as<String>();
    String tags = row["tags"].as<String>();
    title.trim();
    tags.trim();
    if (title.length() > 160 || tags.length() > 384) return false;
    for (const String *field : {&title, &tags}) {
        for (size_t i = 0; i < field->length(); ++i)
            if (uint8_t((*field)[i]) < 32) return false;
    }
    out.title = title;
    out.tags = tags;
    return true;
}
} // namespace

bool PhotoDetails::parse(const char *json, size_t length, const bool *visionWide) {
    StaticJsonDocument<1536> doc;
    if (deserializeJson(doc, json, length, DeserializationOption::NestingLimit(2)) ||
        !readFields(doc.as<JsonObjectConst>(), *this))
        return false;
    // Manual edits cannot set or invalidate the frame's crop.
    if (!visionWide) return true;
    const auto point = doc[*visionWide ? "x" : "y"];
    if (!point.is<int>()) return false;
    crop = SmartCrop::point(point.as<int>(), *visionWide);
    return crop.valid();
}

void PhotoDetails::write(JsonObject row) const {
    row["title"] = title;
    row["tags"] = tags;
    row["ai"] = fromAI;
    row["favorite"] = favorite;
    if (crop.valid()) {
        auto box = row.createNestedObject("crop");
        box["start"] = crop.start;
        box["span"] = crop.span;
        box["wide"] = crop.wide;
        box["ai"] = crop.ai;
        if (SmartCrop::validStart(crop.manual)) box["manual"] = crop.manual;
    }
}

PhotoDetails Catalog::get(uint32_t id, bool *readable) const {
    if (readable) *readable = false;
    std::lock_guard<std::mutex> guard(lock);
    PhotoDetails fields;
    if (!store || !id) return fields;
    String name = fileName(id);
    if (!store->exists(name)) name += ".bak";
    if (!store->exists(name)) {
        if (readable) *readable = true; // Older JPEGs may have no sidecar yet.
        return fields;
    }
    File file = store->open(name, FILE_READ);
    StaticJsonDocument<1536> doc;
    if (file && file.size() <= 1536 && !deserializeJson(doc, file) &&
        readFields(doc.as<JsonObjectConst>(), fields)) {
        if (readable) *readable = true;
        fields.fromAI = doc["ai"] | false;
        fields.favorite = doc["favorite"] | false;
        JsonObjectConst box = doc["crop"];
        SmartCrop crop{box["start"] | -1, box["span"] | 0, box["wide"] | false, box["ai"] | false};
        const int manual = box["manual"] | -1;
        if (SmartCrop::validStart(manual)) crop.manual = manual;
        if (crop.valid() && box["wide"].is<bool>()) fields.crop = crop;
    }
    return fields;
}

bool Catalog::save(uint32_t id, const PhotoDetails &details) {
    std::lock_guard<std::mutex> guard(lock);
    if (!store || !id) return false;
    const String name = fileName(id), temp = name + ".tmp", backup = name + ".bak";
    StaticJsonDocument<1024> doc;
    details.write(doc.to<JsonObject>());
    if (doc.overflowed()) return false;
    File file = store->open(temp, FILE_WRITE);
    if (!file) return false;
    const size_t written = serializeJson(doc, file);
    file.flush();
    const bool complete = written == measureJson(doc) && file.size() == written;
    file.close();
    if (!complete) {
        store->remove(temp);
        return false;
    }
    // FAT cannot replace a live file with rename. Readers fall back to .bak
    // if power was lost between these two moves.
    if (store->exists(name)) {
        if (store->exists(backup)) store->remove(backup);
        if (!store->rename(name, backup)) {
            store->remove(temp);
            return false;
        }
    }
    if (!store->rename(temp, name)) {
        if (store->exists(backup)) store->rename(backup, name);
        store->remove(temp);
        return false;
    }
    if (store->exists(backup)) store->remove(backup);
    return true;
}

void Catalog::erase(uint32_t id) {
    std::lock_guard<std::mutex> guard(lock);
    if (!store || !id) return;
    for (const char *suffix : {"", ".bak", ".tmp"}) {
        const auto name = fileName(id) + suffix;
        if (store->exists(name)) store->remove(name);
    }
}
