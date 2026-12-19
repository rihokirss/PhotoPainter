#pragma once
#include <cstring>

inline bool validLocalName(const char *s) {
    const size_t n = strlen(s);
    if (!n || n > 32 || s[0] == '-' || s[n - 1] == '-' || !strcmp(s, "photopainter")) return false;
    return strspn(s, "abcdefghijklmnopqrstuvwxyz0123456789-") == n;
}
