#include "ota.h"
#include "jobs.h"
#include <esp_ota_ops.h>
#include <mbedtls/pk.h>
#include <mbedtls/sha256.h>

extern const char updateKey[] asm("_binary_assets_update_public_pem_start");
namespace {
// HTTP handlers run on the same server task. A challenge is valid once.
char nonce[33]{};
uint32_t issued;

bool unhex(const char *text, uint8_t *bytes, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        auto digit = [](char c) {
            return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
        };
        int a = digit(text[2 * i]), b = digit(text[2 * i + 1]);
        if (a < 0 || b < 0) return false;
        bytes[i] = a * 16 + b;
    }
    return true;
}

bool verifySignature(const char *data, size_t length, const char *signature) {
    const size_t size = strlen(signature) / 2;
    uint8_t der[74], signedHash[32];
    if (size < 8 || size > sizeof(der) || !unhex(signature, der, size)) return false;
    if (mbedtls_sha256_ret(reinterpret_cast<const uint8_t *>(data), length, signedHash, 0)) return false;
    mbedtls_pk_context pub;
    mbedtls_pk_init(&pub);
    bool ok = mbedtls_pk_parse_public_key(&pub, reinterpret_cast<const uint8_t *>(updateKey),
                                          strlen(updateKey) + 1) == 0 &&
              mbedtls_pk_verify(&pub, MBEDTLS_MD_SHA256, signedHash, 32, der, size) == 0;
    mbedtls_pk_free(&pub);
    return ok;
}

bool authorized(httpd_req_t *req, uint8_t digest[32]) {
    char hash[65], signature[149];
    if (!nonce[0] || millis() - issued > 60000 ||
        httpd_req_get_hdr_value_str(req, "X-Digest", hash, sizeof(hash)) != ESP_OK ||
        httpd_req_get_hdr_value_str(req, "X-Signature", signature, sizeof(signature)) != ESP_OK ||
        strlen(hash) != 64 || strlen(signature) % 2 || !unhex(hash, digest, 32))
        return false;
    char challenge[120];
    int n = snprintf(challenge, sizeof(challenge), "%s.%u.%s", nonce, unsigned(req->content_len), hash);
    const bool ok = verifySignature(challenge, n, signature);
    if (ok) nonce[0] = 0;
    return ok;
}
esp_err_t reject(httpd_req_t *req, const char *status, const char *why) {
    httpd_resp_set_status(req, status);
    httpd_resp_sendstr(req, why);
    return ESP_FAIL;
}
} // namespace

bool verifyRelease(const char *text, const char *signature, const char *hash, uint8_t digest[32]) {
    return verifySignature(text, signature - text, signature) && unhex(hash, digest, 32);
}

esp_err_t otaInfo(httpd_req_t *req) {
    const auto part = esp_ota_get_running_partition();
    const auto next = esp_ota_get_next_update_partition(nullptr);
    uint8_t bytes[16];
    esp_fill_random(bytes, sizeof(bytes));
    for (unsigned i = 0; i < sizeof(bytes); ++i)
        snprintf(nonce + 2 * i, 3, "%02x", bytes[i]);
    issued = millis();
    char elf[65];
    const auto app = esp_ota_get_app_description();
    for (unsigned i = 0; i < 32; ++i)
        snprintf(elf + 2 * i, 3, "%02x", app->app_elf_sha256[i]);
    char json[260];
    snprintf(json, sizeof(json),
             "{\"nonce\":\"%s\",\"slot\":\"%s\",\"next\":\"%s\",\"size\":%u,\"elf\":\"%s\"}", nonce,
             part->label, next ? next->label : "", next ? unsigned(next->size) : 0, elf);
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, json);
}

esp_err_t otaUpload(httpd_req_t *req) {
    uint8_t expected[32];
    if (!authorized(req, expected)) return reject(req, "403 Forbidden", "Invalid update signature");
    const auto next = esp_ota_get_next_update_partition(nullptr);
    if (!next || req->content_len < 256 || req->content_len > next->size)
        return reject(req, "400 Bad Request", "Invalid image size");
    if (busy.exchange(true)) return reject(req, "409 Conflict", "Frame busy");
    lastActivity = millis();
    esp_ota_handle_t handle;
    mbedtls_sha256_context sha;
    mbedtls_sha256_init(&sha);
    bool started = esp_ota_begin(next, req->content_len, &handle) == ESP_OK;
    bool ok = started && mbedtls_sha256_starts_ret(&sha, 0) == 0;
    uint8_t chunk[1536], hash[32];
    size_t left = req->content_len;
    while (ok && left && millis() - lastActivity.load() < 180000) {
        int n = httpd_req_recv(req, reinterpret_cast<char *>(chunk), std::min(left, sizeof(chunk)));
        if (n <= 0) {
            ok = false;
            break;
        }
        ok = mbedtls_sha256_update_ret(&sha, chunk, n) == 0 && esp_ota_write(handle, chunk, n) == ESP_OK;
        left -= n;
    }
    ok = ok && !left && mbedtls_sha256_finish_ret(&sha, hash) == 0 && !memcmp(hash, expected, 32);
    mbedtls_sha256_free(&sha);
    if (ok)
        ok = esp_ota_end(handle) == ESP_OK;
    else if (started)
        esp_ota_abort(handle);
    if (!ok || esp_ota_set_boot_partition(next) != ESP_OK) {
        busy = false;
        return reject(req, "400 Bad Request", "Update rejected, previous firmware retained");
    }
    httpd_resp_sendstr(req, "Verified");
    delay(500);
    ESP.restart();
    return ESP_OK;
}
