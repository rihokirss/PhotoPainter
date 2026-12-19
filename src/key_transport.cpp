#include "key_transport.h"
#include "key_settings.h"
#include <sodium.h>
#include "wifi_profile.h"

namespace {
// Both handlers run on the single HTTP server task. A new challenge replaces
// the previous one. Only the ephemeral public key ever leaves the frame.
uint8_t secret[crypto_box_SECRETKEYBYTES];
uint32_t issued;
bool active = false, wifiChallenge = false;
constexpr size_t prefix = crypto_box_PUBLICKEYBYTES + crypto_box_NONCEBYTES;
constexpr size_t overhead = prefix + crypto_box_MACBYTES;
} // namespace

void discardChallenge() {
    active = false;
    sodium_memzero(secret, sizeof(secret));
}

esp_err_t issueKeyChallenge(httpd_req_t *req) {
    active = false;
    uint8_t publicKey[crypto_box_PUBLICKEYBYTES];
    if (sodium_init() < 0 || crypto_box_keypair(publicKey, secret) != 0)
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Krüptimine ebaõnnestus");
    wifiChallenge = !strcmp(req->uri, "/api/wifi");
    issued = millis();
    active = true;
    lastActivity = issued;
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    httpd_resp_set_hdr(req, "Cross-Origin-Resource-Policy", "same-origin");
    httpd_resp_set_type(req, "application/octet-stream");
    return httpd_resp_send(req, reinterpret_cast<char *>(publicKey), sizeof(publicKey));
}

void freeJobPayload(Job &job) {
    if (job.payload && (job.action == Action::SetKey || job.action == Action::Wifi))
        sodium_memzero(job.payload, job.size);
    free(job.payload);
    job.payload = nullptr;
}

bool readKeyJob(httpd_req_t *req, Job &job) {
    const bool wifi = !strcmp(req->uri, "/api/wifi");
    if (!active || wifi != wifiChallenge) return false;
    active = false;
    uint8_t packet[overhead + keySettings::maxLength];
    const size_t size = req->content_len;
    size_t used = 0;
    while (size > overhead && size <= sizeof(packet) && used < size && millis() - issued < 30000) {
        const int n = httpd_req_recv(req, reinterpret_cast<char *>(packet + used), size - used);
        if (n <= 0) break;
        used += n;
    }
    uint8_t plain[keySettings::maxLength] = {};
    const bool ok = size > overhead && used == size && millis() - issued < 30000 &&
                    crypto_box_open_easy(plain, packet + prefix, size - prefix,
                                         packet + crypto_box_PUBLICKEYBYTES, packet, secret) == 0;
    sodium_memzero(secret, sizeof(secret));
    if (!ok) return false;
    const auto len = size - overhead;
    bool accepted = true;
    if (wifi) {
        WifiProfile profile;
        accepted = profile.parse(reinterpret_cast<const char *>(plain), len);
        sodium_memzero(&profile, sizeof(profile));
        if (accepted) {
            job.action = Action::Wifi;
            job.size = len;
            job.payload = static_cast<uint8_t *>(malloc(len));
            if (job.payload)
                memcpy(job.payload, plain, len);
            else
                accepted = false;
        }
    } else if (len == 5 && !memcmp(plain, "check", 5))
        job.action = Action::CheckKey;
    else if (len == 6 && !memcmp(plain, "remove", 6))
        job.action = Action::RemoveKey;
    else if (keySettings::valid(plain, len)) {
        job.action = Action::SetKey;
        job.size = len;
        job.payload = static_cast<uint8_t *>(malloc(len + 1));
        if (job.payload)
            memcpy(job.payload, plain, len);
        else
            accepted = false;
        if (job.payload) job.payload[len] = 0;
    } else
        accepted = false;
    sodium_memzero(plain, sizeof(plain));
    return accepted;
}
