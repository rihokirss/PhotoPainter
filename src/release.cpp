#include "frame.h"
#include "release.h"
#include "ota.h"
#include <esp_http_client.h>
#include <esp_ota_ops.h>
#include <mbedtls/sha256.h>
#include <memory>

extern const char gitRoots[] asm("_binary_assets_github_pem_start");
namespace {
const char base[] = "https://github.com/rihokirss/PhotoPainter/releases/";
esp_err_t captureLocation(esp_http_client_event_t *event) {
    if (event->event_id == HTTP_EVENT_ON_HEADER && !strcasecmp(event->header_key, "Location"))
        *static_cast<String *>(event->user_data) = event->header_value;
    return ESP_OK;
}

// Only follow HTTPS redirects to GitHub's release CDN. A fresh client per
// hop verifies the new hostname. No device credentials are sent.
size_t fetch(String url, uint8_t *out, size_t limit) {
    const uint32_t started = millis();
    for (unsigned hop = 0; hop < 4; ++hop) {
        esp_http_client_config_t config{};
        config.url = url.c_str();
        config.cert_pem = gitRoots;
        config.timeout_ms = 12000;
        config.disable_auto_redirect = true;
        String location;
        config.event_handler = captureLocation;
        config.user_data = &location;
        config.buffer_size = 4096;
        config.buffer_size_tx = 4096;
        auto client = esp_http_client_init(&config);
        if (!client) return 0;
        const bool opened = esp_http_client_open(client, 0) == ESP_OK;
        const int64_t length = opened ? esp_http_client_fetch_headers(client) : -1;
        const int status = esp_http_client_get_status_code(client);
        size_t used = 0;
        if (status == 200 && length >= 0 && uint64_t(length) <= limit) {
            while (used < limit && millis() - started < 150000 && (!length || used < size_t(length))) {
                const auto n = esp_http_client_read(client, reinterpret_cast<char *>(out + used),
                                                    std::min(size_t(4096), limit - used));
                if (n <= 0) break;
                used += n;
            }
        }
        const bool complete = esp_http_client_is_complete_data_received(client);
        esp_http_client_cleanup(client);
        if (length < 0 || millis() - started > 150000) return 0;
        if (status == 200) return complete && (!length || size_t(length) == used) ? used : 0;
        if (status != 301 && status != 302 && status != 307 && status != 308) return 0;
        if (!location.startsWith(base) &&
            !location.startsWith("https://release-assets.githubusercontent.com/") &&
            !location.startsWith("https://objects.githubusercontent.com/"))
            return 0;
        url = location;
    }
    return 0;
}

const char *install(const release::Manifest &m, const uint8_t hash[32]) {
    const auto next = esp_ota_get_next_update_partition(nullptr);
    if (!next || m.size > next->size) return "Uuendus ei mahu mällu";
    std::unique_ptr<uint8_t, decltype(&free)> image(static_cast<uint8_t *>(ps_malloc(m.size)), free);
    if (!image) return "Uuenduseks ei jätku mälu";
    const auto n = fetch(String(base) + "download/v" + m.tag + "/photopainter.bin", image.get(), m.size);
    uint8_t actual[32];
    if (n != m.size || image.get()[0] != 0xe9 || mbedtls_sha256_ret(image.get(), n, actual, 0) ||
        memcmp(hash, actual, 32))
        return "Püsivara allalaadimine või kontroll ebaõnnestus";
    const auto supply = measure();
    if (!release::powered(supply.usb, supply.battery)) return "Ühenda laadija";
    esp_ota_handle_t handle;
    if (esp_ota_begin(next, n, &handle) != ESP_OK) return "Uuendust ei saanud alustada";
    for (size_t i = 0; i < n; i += 4096) {
        if (esp_ota_write(handle, image.get() + i, std::min(size_t(4096), n - i)) != ESP_OK) {
            esp_ota_abort(handle);
            return "Püsivara kirjutamine ebaõnnestus";
        }
        delay(1);
    }
    if (esp_ota_end(handle) != ESP_OK || esp_ota_set_boot_partition(next) != ESP_OK)
        return "Uus püsivara ei läbinud kontrolli";
    ESP.restart();
    return nullptr;
}
} // namespace

void Frame::checkRelease() {
    readings = measure();
    if (!release::powered(readings.usb, readings.battery)) return finish("Ühenda laadija");
    if (!clockReady() || !WiFi.isConnected()) return finish("Ootan Wi-Fi ühendust ja võrgukella");
    lastCheck = time(nullptr);
    prefs.putUInt("lastCheck", lastCheck);
    setState("Kontrollin GitHubi väljalaset", indicators::Mode::Work);
    char text[320]{};
    const auto n = fetch(String(base) + "latest/download/photopainter.manifest",
                         reinterpret_cast<uint8_t *>(text), sizeof(text) - 1);
    release::Manifest manifest;
    uint8_t digest[32];
    const char *error = nullptr;
    if (!n)
        error = "GitHubi väljalaset ei saanud lugeda";
    else if (strlen(text) != n || !manifest.parse(text) ||
             !verifyRelease(text, manifest.signature, manifest.digest, digest))
        error = "Väljalaske allkiri või vorming ei sobi";
    else if (manifest.code > release::current()) {
        setState("Laadin alla allkirjastatud püsivara", indicators::Mode::Work);
        error = install(manifest, digest);
    }
    updateResult = error ? error : "Uusim versioon on kasutusel";
    finish(error);
}
