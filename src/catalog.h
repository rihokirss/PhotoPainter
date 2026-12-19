#pragma once
#include "smart_crop.h"
#include <ArduinoJson.h>
#include <FS.h>
#include <mutex>

struct PhotoDetails {
    String title;
    String tags;
    bool fromAI = false, favorite = false;

    SmartCrop crop;
    bool parse(const char *json, size_t length, const bool *visionWide = nullptr);
    void write(JsonObject row) const;
    bool empty() const { return title.isEmpty() && tags.isEmpty(); }
};

// One sidecar per JPEG. No gallery-size-dependent allocation on the ESP.
class Catalog {
  public:
    void begin(fs::FS *disk) { store = disk; }
    PhotoDetails get(uint32_t id, bool *readable = nullptr) const;
    bool save(uint32_t id, const PhotoDetails &details);
    void erase(uint32_t id);

  private:
    fs::FS *store = nullptr;
    mutable std::mutex lock;
};
