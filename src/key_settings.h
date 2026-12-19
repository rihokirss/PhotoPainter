#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace keySettings {
constexpr size_t maxLength = 300;

inline bool valid(const uint8_t *key, size_t size) {
    if (!key || size < 20 || size > maxLength || memcmp(key, "sk-", 3) != 0) return false;
    for (size_t i = 3; i < size; ++i) {
        const auto c = key[i];
        if (c < 33 || c > 126) return false;
    }
    return true;
}

inline const char *checkError(int status) {
    if (status == 200) return nullptr;
    if (status == 401) return "OpenAI ei tunnistanud võtit. Kontrolli, kas see kehtib.";
    if (status == 403) return "OpenAI keelas kontrolli. Kontrolli mudeliloendi lugemisõigust.";
    if (status == 429) return "OpenAI päringulimiit on täis. Proovi hiljem uuesti.";
    return "Võtme kontroll ebaõnnestus. Proovi hiljem uuesti.";
}
} // namespace keySettings
