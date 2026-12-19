#include "openai_http.h"
extern const char trust[] asm("_binary_assets_roots_pem_start");

static int requestOpenAI(const char *url, const String &key, const char *body, size_t length, int timeoutMs,
                         http_event_handle_cb callback, void *sink) {
    esp_http_client_config_t config{};
    config.url = url;
    config.cert_pem = trust;
    config.timeout_ms = timeoutMs;
    config.disable_auto_redirect = true;
    config.event_handler = callback;
    config.user_data = sink;
    config.buffer_size = 4096;
    auto http = esp_http_client_init(&config);
    if (!http) return 0;
    const bool ready =
        esp_http_client_set_method(http, body ? HTTP_METHOD_POST : HTTP_METHOD_GET) == ESP_OK &&
        esp_http_client_set_header(http, "Content-Type", "application/json") == ESP_OK &&
        esp_http_client_set_header(http, "Authorization", ("Bearer " + key).c_str()) == ESP_OK &&
        (!body || esp_http_client_set_post_field(http, body, length) == ESP_OK);
    int status = 0;
    if (ready && esp_http_client_perform(http) == ESP_OK) status = esp_http_client_get_status_code(http);
    esp_http_client_cleanup(http);
    return status;
}

int postOpenAI(const char *url, const String &key, const char *body, size_t length, int timeoutMs,
               http_event_handle_cb callback, void *sink) {
    return requestOpenAI(url, key, body, length, timeoutMs, callback, sink);
}

int checkOpenAIKey(const String &key) {
    // Discard the body even on failure. Upstream error messages may include key fragments.
    return requestOpenAI("https://api.openai.com/v1/models", key, nullptr, 0, 12000, nullptr, nullptr);
}
