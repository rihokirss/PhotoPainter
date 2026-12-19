#include "ai.h"
#include "photo.h"
#include "openai_http.h"
#include <ArduinoJson.h>
#include <mbedtls/base64.h>

namespace {
struct ImageReader {
    uint8_t *jpeg;
    size_t bytes = 0;
    String prefix;
    bool reading = false, done = false, bad = false;
    unsigned char quartet[4];
    int used = 0;

    void consume(const char *buffer, int count) {
        for (int i = 0; i < count && !bad && !done; ++i) {
            char value = buffer[i];
            if (!reading) {
                if (prefix.length() >= 8192) {
                    bad = true;
                    break;
                }
                if (!isspace(static_cast<unsigned char>(value))) prefix += value;
                if (prefix.endsWith("\"b64_json\":\"")) reading = true;
                continue;
            }
            if (value == '"') {
                done = used == 0;
                bad = !done;
                break;
            }
            quartet[used++] = value;
            if (used == 4) {
                size_t written = 0;
                if (mbedtls_base64_decode(jpeg + bytes, maxPhoto - bytes, &written, quartet, 4))
                    bad = true;
                else
                    bytes += written;
                used = 0;
            }
        }
    }
};

esp_err_t onImage(esp_http_client_event_t *event) {
    if (event->event_id == HTTP_EVENT_ON_DATA) {
        auto reader = static_cast<ImageReader *>(event->user_data);
        reader->consume(static_cast<const char *>(event->data), event->data_len);
    }
    return ESP_OK;
}
} // namespace

size_t generate(const String &key, const String &prompt, uint8_t *jpeg, int &status, bool wide) {
    DynamicJsonDocument body(4096);
    body["model"] = "gpt-image-2.5-flare";
    body["prompt"] = String(wide ? "Landscape 5:3" : "Portrait 3:5") +
                     " for a six-color e-paper frame. Realistic photo unless requested otherwise. "
                     "Keep the whole subject including head, feet and tail in frame, leave breathing room. "
                     "Clear shapes, good contrast and vivid natural colors. No added text. Request: " +
                     prompt;
    body["size"] = wide ? "1600x960" : "960x1600";
    body["quality"] = "medium";
    body["output_format"] = "jpeg";
    body["output_compression"] = 88;
    String json;
    serializeJson(body, json);
    ImageReader reader;
    reader.jpeg = jpeg;
    status = postOpenAI("https://api.openai.com/v1/images/generations", key, json.c_str(), json.length(),
                        180000, onImage, &reader);
    return status == 200 && reader.done && !reader.bad ? reader.bytes : 0;
}
