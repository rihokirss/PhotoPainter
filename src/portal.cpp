#include "ota.h"
#include "local_name.h"
#include "key_transport.h"
#include "wifi_profile.h"
#include "slideshow.h"
#include "trash.h"
#include "portal.h"
#include <esp_http_server.h>
#include <mutex>

#include "portal_bundle.h"
std::atomic<bool> busy{false}, galleryChanged{false};
std::atomic<uint32_t> lastActivity{0};

namespace {
std::mutex statusLock;
String snapshot, networkSnapshot = "{}";
httpd_handle_t server = nullptr;
std::atomic<bool> accepting{false};
std::atomic<const char *> setupStage{"idle"};
Gallery *images;
QueueHandle_t commands;

esp_err_t fail(httpd_req_t *req, const char *status, const char *message) {
    httpd_resp_set_status(req, status);
    httpd_resp_set_type(req, "text/plain; charset=utf-8");
    httpd_resp_sendstr(req, message);
    return ESP_FAIL;
}

bool parseId(httpd_req_t *req, uint32_t &id) {
    char query[40], number[12];
    if (httpd_req_get_url_query_str(req, query, sizeof(query)) != ESP_OK ||
        httpd_query_key_value(query, "id", number, sizeof(number)) != ESP_OK || !number[0] ||
        strspn(number, "0123456789") != strlen(number))
        return false;
    id = strtoul(number, nullptr, 10);
    return id != UINT32_MAX;
}

bool parseTone(httpd_req_t *req, Job &job) {
    if (!parseId(req, job.id) || job.id > 44) return false;
    job.tone = images->tone();
    job.tone.processing = 1; // Older clients send only adjustments.
    job.tone.brightness = int(job.id) - 20;
    char query[40];
    if (httpd_req_get_url_query_str(req, query, sizeof(query)) != ESP_OK) return false;
    auto read = [&](const char *key, int8_t &field) {
        char number[6];
        auto result = httpd_query_key_value(query, key, number, sizeof(number));
        if (result == ESP_ERR_NOT_FOUND) return true; // Older brightness-only clients.
        if (result != ESP_OK || !number[0]) return false;
        char *end;
        long value = strtol(number, &end, 10);
        if (*end || value < -128 || value > 127) return false;
        field = int8_t(value);
        return true;
    };
    return read("sat", job.tone.saturation) && read("contrast", job.tone.contrast) &&
           read("on", job.tone.processing) && job.tone.valid();
}

esp_err_t home(httpd_req_t *req) {
    lastActivity = millis();
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    httpd_resp_set_hdr(req, "X-Frame-Options", "DENY");
    httpd_resp_set_hdr(req, "Content-Encoding", "gzip");
    return httpd_resp_send(req, reinterpret_cast<const char *>(webUI), sizeof(webUI));
}

esp_err_t status(httpd_req_t *req) {
    String value;
    {
        std::lock_guard<std::mutex> guard(statusLock);
        value = snapshot;
    }
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_sendstr(req, value.c_str());
}

esp_err_t photo(httpd_req_t *req) {
    uint32_t id;
    const uint8_t *data;
    size_t length;
    if (!parseId(req, id) || !images->read(id, data, length))
        return fail(req, "404 Not Found", "Foto puudub");
    httpd_resp_set_type(req, "image/jpeg");
    httpd_resp_set_hdr(req, "Cache-Control", "private, max-age=3600");
    httpd_resp_set_hdr(req, "Cross-Origin-Resource-Policy", "same-origin");
    esp_err_t result = httpd_resp_send(req, reinterpret_cast<const char *>(data), length);
    images->release(data);
    return result;
}

extern const uint8_t styleStart[] asm("_binary_assets_styles_webp_start");
extern const uint8_t styleEnd[] asm("_binary_assets_styles_webp_end");

esp_err_t styles(httpd_req_t *req) {
    httpd_resp_set_type(req, "image/webp");
    httpd_resp_set_hdr(req, "Cache-Control", "public, max-age=86400");
    return httpd_resp_send(req, reinterpret_cast<const char *>(styleStart), styleEnd - styleStart);
}

esp_err_t older(httpd_req_t *req) {
    uint32_t before;
    if (!parseId(req, before)) return fail(req, "400 Bad Request", "Vigane foto number");
    StaticJsonDocument<512> page;
    images->list(page.to<JsonArray>(), before);
    String json;
    serializeJson(page, json);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_sendstr(req, json.c_str());
}

esp_err_t catalogPage(httpd_req_t *req) {
    uint32_t before;
    if (!parseId(req, before)) return fail(req, "400 Bad Request", "Vigane foto number");
    StaticJsonDocument<512> ids;
    const bool trashPage = !strncmp(req->uri, "/api/trash?", 11);
    if (trashPage)
        images->listTrash(ids.to<JsonArray>(), before ? before : UINT32_MAX);
    else
        images->list(ids.to<JsonArray>(), before ? before : UINT32_MAX);
    // Build one entry at a time; JSON for a large card is paginated.
    String json = "[";
    for (uint32_t id : ids.as<JsonArray>()) {
        StaticJsonDocument<1024> entry;
        entry["id"] = id;
        if (trashPage) entry["expires"] = images->removedAt(id) + trash::retention;
        images->details(id).write(entry.as<JsonObject>());
        if (json.length() > 1) json += ',';
        serializeJson(entry, json);
    }
    json += ']';
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_sendstr(req, json.c_str());
}

esp_err_t roomImage(httpd_req_t *req) {
    auto snapshot = images->climate();
    if (!snapshot.valid) return fail(req, "404 Not Found", "Näidud puuduvad");
    auto bmp = images->climateBmp();
    if (!bmp) return fail(req, "503 Service Unavailable", "Mälu ei jätku");
    httpd_resp_set_type(req, "image/bmp");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    esp_err_t result = httpd_resp_send(req, reinterpret_cast<const char *>(bmp), roomBmpSize);
    free(bmp);
    return result;
}

esp_err_t networks(httpd_req_t *req) {
    String value;
    {
        std::lock_guard<std::mutex> guard(statusLock);
        value = networkSnapshot;
    }
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_sendstr(req, value.c_str());
}

esp_err_t setupStatus(httpd_req_t *req) {
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_sendstr(req, setupStage.load());
}

esp_err_t setupPage(httpd_req_t *req) {
    // OS connectivity checks may request "/" on a probe hostname.
    // Always move to the frame's origin before showing the form.
    char host[48]{};
    httpd_req_get_hdr_value_str(req, "Host", host, sizeof(host));
    if (strcmp(req->uri, "/") || (strcmp(host, "192.168.4.1") && strcmp(host, "192.168.4.1:80"))) {
        if (!strncmp(req->uri, "/api/", 5)) return fail(req, "404 Not Found", "Puudub");
        httpd_resp_set_status(req, "302 Found");
        httpd_resp_set_hdr(req, "Location", "http://192.168.4.1/");
        return httpd_resp_sendstr(req, "");
    }
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    httpd_resp_set_hdr(req, "X-Frame-Options", "DENY");
    httpd_resp_set_hdr(req, "Content-Encoding", "gzip");
    return httpd_resp_send(req, reinterpret_cast<const char *>(setupUI), sizeof(setupUI));
}

// Setup owns busy for the whole AP lifetime. Only one proposal can wait
// for the physical KEY, and no new request may replace that proposal.
esp_err_t setupPost(httpd_req_t *req) {
    char header[8];
    if (httpd_req_get_hdr_value_str(req, "X-Painter", header, sizeof(header)) != ESP_OK ||
        strcmp(header, "1"))
        return fail(req, "403 Forbidden", "Puuduv päis");
    if (!accepting.exchange(false)) return fail(req, "409 Conflict", "Seadistus on pooleli");
    Job job{Action::ScanWifi};
    if ((!strcmp(req->uri, "/api/wifi") && (!readKeyJob(req, job) || job.action != Action::Wifi)) ||
        xQueueSend(commands, &job, 0) != pdTRUE) {
        freeJobPayload(job);
        accepting = true;
        return fail(req, "400 Bad Request", "Kontrolli andmeid ja proovi uuesti.");
    }
    httpd_resp_set_status(req, "202 Accepted");
    return httpd_resp_sendstr(req, "OK");
}

esp_err_t post(httpd_req_t *req) {
    char header[8];
    if (httpd_req_get_hdr_value_str(req, "X-Painter", header, sizeof(header)) != ESP_OK ||
        strcmp(header, "1"))
        return fail(req, "403 Forbidden", "Puuduv päis");
    if (busy.exchange(true)) return fail(req, "409 Conflict", "Raam on hõivatud");
    Job job{};
    auto reject = [&](const char *why) {
        freeJobPayload(job);
        busy = false;
        return fail(req, "400 Bad Request", why);
    };
    if (!strncmp(req->uri, "/api/focus?", 11)) {
        uint32_t id;
        char query[40], value[5];
        if (!parseId(req, id) || !id || httpd_req_get_url_query_str(req, query, sizeof(query)) != ESP_OK ||
            httpd_query_key_value(query, "start", value, sizeof(value)) != ESP_OK || !value[0] ||
            (strcmp(value, "auto") && strspn(value, "0123456789") != strlen(value)))
            return reject("Vigane fookuspunkt");
        const int start = !strcmp(value, "auto") ? -1 : atoi(value);
        bool redraw = false;
        if (!images->setFocus(id, start, redraw)) return reject("Fookust ei saanud salvestada");
        lastActivity = millis();
        galleryChanged = true;
        if (redraw) {
            job = {images->climate().valid ? Action::RefocusRoom : Action::Show, id};
            if (xQueueSend(commands, &job, 0) != pdTRUE)
                return reject("Fookus salvestati, kuid ekraan ei uuenenud");
            httpd_resp_set_status(req, "202 Accepted");
        } else
            busy = false;
        return httpd_resp_sendstr(req, "OK");
    }
    if (!strncmp(req->uri, "/api/details?", 13)) {
        uint32_t id;
        char json[1537];
        if (!parseId(req, id) || !id || !req->content_len || req->content_len >= sizeof(json))
            return reject("Kontrolli pealkirja ja märksõnu");
        size_t used = 0;
        while (used < req->content_len) {
            const int n = httpd_req_recv(req, json + used, req->content_len - used);
            if (n <= 0) return reject("Ülekanne katkes");
            used += n;
        }
        PhotoDetails details;
        if (!details.parse(json, used)) return reject("Pealkiri või märksõnad on liiga pikad või vigased");
        if (!images->describe(id, details)) return reject("Kirjeldust ei saanud salvestada");
        lastActivity = millis();
        galleryChanged = true;
        busy = false;
        return httpd_resp_sendstr(req, "OK");
    }
    if (!strncmp(req->uri, "/api/restore?", 13) || !strncmp(req->uri, "/api/favorite?", 14) ||
        !strncmp(req->uri, "/api/unfavorite?", 16)) {
        uint32_t id;
        if (!parseId(req, id)) return reject("Vigane foto number");
        const bool restore = !strncmp(req->uri, "/api/restore?", 13);
        const bool ok =
            restore ? images->restore(id) : images->favorite(id, !strncmp(req->uri, "/api/favorite?", 14));
        if (!ok) return reject(restore ? "Fotot ei saanud taastada" : "Lemmikuid ei saanud salvestada");
        lastActivity = millis();
        galleryChanged = true;
        busy = false;
        return httpd_resp_sendstr(req, "OK");
    }
    if (!strncmp(req->uri, "/api/delete?", 12)) {
        if (!trash::validTime(time(nullptr))) return reject("Ootan võrgukella");
        uint32_t id;
        if (!parseId(req, id) || !images->remove(id))
            return reject("Fotot ei saanud kustutada. Vali esmalt raamile teine foto.");
        lastActivity = millis();
        galleryChanged = true;
        busy = false;
        return httpd_resp_sendstr(req, "OK");
    }
    const bool generate = !strcmp(req->uri, "/api/generate");
    const bool wifi = !strcmp(req->uri, "/api/wifi");
    const bool localName = !strcmp(req->uri, "/api/local-name");
    if (!strcmp(req->uri, "/api/check-release")) {
        job.action = Action::CheckRelease;
    } else if (!strcmp(req->uri, "/api/scan")) {
        job.action = Action::ScanWifi;
    } else if (localName || !strcmp(req->uri, "/api/forget") || !strcmp(req->uri, "/api/rejoin")) {
        job.action = !strcmp(req->uri, "/api/forget") ? Action::ForgetWifi : Action::JoinSaved;
        job.size = req->content_len;
        if (!job.size || job.size > 32) return reject("Vigane võrgu nimi");
        job.payload = static_cast<uint8_t *>(malloc(job.size + 1));
        if (!job.payload) return reject("Mälu ei jätku");
        for (size_t used = 0; used < job.size;) {
            const int n = httpd_req_recv(req, reinterpret_cast<char *>(job.payload + used), job.size - used);
            if (n <= 0) return reject("Ülekanne katkes");
            used += n;
        }
        if (memchr(job.payload, 0, job.size)) return reject("Vigane võrgu nimi");
        job.payload[job.size] = 0;
        if (localName) {
            if (!validLocalName(reinterpret_cast<const char *>(job.payload)))
                return reject("Vigane kohalik nimi");
            job.action = Action::LocalName;
        }
    } else if (wifi) {
        if (!readKeyJob(req, job)) return reject("Kontrolli võrgu nime ja parooli");
    } else if (!strcmp(req->uri, "/api/openai-key")) {
        if (!readKeyJob(req, job)) return reject("Kontrolli API-võtit ja proovi uuesti.");
    } else if (generate || !strcmp(req->uri, "/api/upload")) {
        job.action = generate ? Action::Generate : Action::Upload;
        job.size = req->content_len;
        if (generate) {
            if (!job.size || job.size > 2048) return reject("Kirjuta lühem pildisoov (kuni 2048 baiti).");
        } else if (job.size < 4 || job.size > 600000)
            return reject("Sobimatu failisuurus");
        job.payload = static_cast<uint8_t *>(ps_malloc(job.size + 1));
        if (!job.payload) return reject("Mälu ei jätku");
        size_t received = 0;
        uint32_t start = millis();
        while (received < job.size && millis() - start < 30000) {
            int n =
                httpd_req_recv(req, reinterpret_cast<char *>(job.payload + received), job.size - received);
            if (n <= 0) return reject("Ülekanne katkes");
            received += n;
        }
        if (received != job.size) return reject("Ülekanne katkes");
        job.payload[received] = 0;
        if (generate) {
            if (memchr(job.payload, 0, received)) return reject("Vigane tekst");
            auto prompt = reinterpret_cast<const char *>(job.payload);
            if (strspn(prompt, " \r\n\t") == received) return reject("Kirjuta pildisoov.");
        } else if (job.payload[0] != 0xff || job.payload[1] != 0xd8)
            return reject("Ootan JPEG-pilti");
    } else if (!strncmp(req->uri, "/api/brightness?", 16)) {
        if (!parseTone(req, job) || images->climate().valid) return reject("Sobimatud toonid või kuvarežiim");
        job.action = Action::Brightness;
    } else if (!strcmp(req->uri, "/api/test-lights"))
        job.action = Action::TestLights;
    else if (!strcmp(req->uri, "/api/climate"))
        job.action = Action::Climate;
    else if (!strcmp(req->uri, "/api/rotate"))
        job.action = Action::Rotate;
    else if (!strcmp(req->uri, "/api/measure") && images->climate().valid)
        job.action = Action::MeasureRoom;
    else if (!strcmp(req->uri, "/api/surprise"))
        job.action = Action::Surprise;
    else if (!parseId(req, job.id))
        return reject("Vigane foto number");
    else if (!strncmp(req->uri, "/api/lights?", 12) && job.id <= 1)
        job.action = Action::LightMode;
    else if (!strncmp(req->uri, "/api/room-mode?", 15) && job.id <= 1)
        job.action = Action::RoomMode;
    else if (!strncmp(req->uri, "/api/orientation?", 17) && job.id <= 1)
        job.action = Action::Orientation;
    else if (!strncmp(req->uri, "/api/slides?", 12) && slideshow::valid(job.id)) {
        char query[48], flags[2];
        if (httpd_req_get_url_query_str(req, query, sizeof(query)) != ESP_OK)
            return reject("Vigane ajastus");
        const auto result = httpd_query_key_value(query, "flags", flags, sizeof(flags));
        if (result != ESP_ERR_NOT_FOUND) {
            if (result != ESP_OK || flags[0] < '0' || flags[0] > '7') return reject("Vigane ajastus");
            job.id |= uint32_t(flags[0] - '0') << 16;
            if (slideshow::Plan::decode(job.id).encode() != job.id) return reject("Vigane ajastus");
        }
        job.action = Action::Slides;
    } else if (!strncmp(req->uri, "/api/trash-current?", 19) && images->selected() == job.id &&
             images->canReplace() && trash::validTime(time(nullptr)))
        job.action = Action::TrashCurrent;
    else if (!strncmp(req->uri, "/api/hybrid?", 12) && job.id && images->selected() == job.id &&
             !images->climate().valid)
        job.action = Action::HybridTest;
    else if (!strncmp(req->uri, "/api/dither?", 12) && job.id && images->selected() == job.id &&
             !images->climate().valid)
        job.action = Action::DitherTest;
    else if (!strncmp(req->uri, "/api/show?", 10))
        job.action = Action::Show;
    else if (!strncmp(req->uri, "/api/crop?", 10) && images->exists(job.id))
        job.action = Action::Crop;
    else if (!strncmp(req->uri, "/api/describe?", 14) && images->exists(job.id))
        job.action = Action::Describe;
    else if (!strncmp(req->uri, "/api/auto?", 10) && job.id <= 1)
        job.action = Action::AutoDescribe;
    else
        return reject("Vigane päring");
    lastActivity = millis();
    if (xQueueSend(commands, &job, 0) != pdTRUE) return reject("Järjekord täis");
    httpd_resp_set_status(req, "202 Accepted");
    return httpd_resp_sendstr(req, "OK");
}
} // namespace

bool stopPortal() {
    if (server && httpd_stop(server) != ESP_OK) return false;
    server = nullptr;
    discardChallenge();
    return true;
}

void setupState(const char *state, bool accept) {
    setupStage = state;
    accepting = accept;
}

void publishNetworks(const String &value) {
    std::lock_guard<std::mutex> guard(statusLock);
    networkSnapshot = value;
}

bool startPortal(Gallery &gallery, bool setup) {
    images = &gallery;
    if (!commands) commands = xQueueCreate(1, sizeof(Job));
    const httpd_uri_t setupRoutes[] = {
        {"/api/networks", HTTP_GET, networks}, {"/api/setup", HTTP_GET, setupStatus},
        {"/api/scan", HTTP_POST, setupPost},   {"/api/wifi", HTTP_GET, issueKeyChallenge},
        {"/api/wifi", HTTP_POST, setupPost},   {"/*", HTTP_GET, setupPage}};
    const httpd_uri_t routes[] = {{"/api/ota", HTTP_GET, otaInfo},
                                  {"/api/ota", HTTP_POST, otaUpload},
                                  {"/", HTTP_GET, home},
                                  {"/api/status", HTTP_GET, status},
                                  {"/api/photo", HTTP_GET, photo},
                                  {"/api/show", HTTP_POST, post},
                                  {"/api/dither", HTTP_POST, post},
                                  {"/api/hybrid", HTTP_POST, post},
                                  {"/api/upload", HTTP_POST, post},
                                  {"/api/rotate", HTTP_POST, post},
                                  {"/api/brightness", HTTP_POST, post},
                                  {"/api/generate", HTTP_POST, post},
                                  {"/api/networks", HTTP_GET, networks},
                                  {"/api/scan", HTTP_POST, post},
                                  {"/api/check-release", HTTP_POST, post},
                                  {"/api/lights", HTTP_POST, post},
                                  {"/api/test-lights", HTTP_POST, post},
                                  {"/api/local-name", HTTP_POST, post},
                                  {"/api/forget", HTTP_POST, post},
                                  {"/api/rejoin", HTTP_POST, post},
                                  {"/api/wifi", HTTP_GET, issueKeyChallenge},
                                  {"/api/wifi", HTTP_POST, post},
                                  {"/api/openai-key", HTTP_GET, issueKeyChallenge},
                                  {"/api/openai-key", HTTP_POST, post},
                                  {"/api/climate", HTTP_POST, post},
                                  {"/api/measure", HTTP_POST, post},
                                  {"/api/room-mode", HTTP_POST, post},
                                  {"/api/orientation", HTTP_POST, post},
                                  {"/api/slides", HTTP_POST, post},
                                  {"/api/surprise", HTTP_POST, post},
                                  {"/api/catalog", HTTP_GET, catalogPage},
                                  {"/api/focus", HTTP_POST, post},
                                  {"/api/details", HTTP_POST, post},
                                  {"/api/crop", HTTP_POST, post},
                                  {"/api/describe", HTTP_POST, post},
                                  {"/api/auto", HTTP_POST, post},
                                  {"/api/gallery", HTTP_GET, older},
                                  {"/room.bmp", HTTP_GET, roomImage},
                                  {"/styles.webp", HTTP_GET, styles},
                                  {"/api/trash", HTTP_GET, catalogPage},
                                  {"/api/restore", HTTP_POST, post},
                                  {"/api/trash-current", HTTP_POST, post},
                                  {"/api/favorite", HTTP_POST, post},
                                  {"/api/unfavorite", HTTP_POST, post},
                                  {"/api/delete", HTTP_POST, post}};
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.lru_purge_enable = true;
    const size_t count =
        setup ? sizeof(setupRoutes) / sizeof(setupRoutes[0]) : sizeof(routes) / sizeof(routes[0]);
    config.max_uri_handlers = count;
    if (setup) {
        config.uri_match_fn = httpd_uri_match_wildcard;
        config.recv_wait_timeout = 3;
        config.send_wait_timeout = 3;
    }
    config.stack_size = 16384;
    if (!commands || httpd_start(&server, &config) != ESP_OK) return false;
    const auto *selected = setup ? setupRoutes : routes;
    for (size_t i = 0; i < count; ++i)
        if (httpd_register_uri_handler(server, &selected[i]) != ESP_OK) {
            stopPortal();
            return false;
        }
    return true;
}

void publishStatus(const String &value) {
    std::lock_guard<std::mutex> guard(statusLock);
    snapshot = value;
}

bool takeJob(Job &job) {
    return commands && xQueueReceive(commands, &job, 0) == pdTRUE;
}
