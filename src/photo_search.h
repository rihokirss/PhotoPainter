#pragma once
#include <string>
#include <algorithm>
#include <cctype>

// UTF-8 Estonian words, case insensitive. Search terms are data, never code.
namespace photoSearch {
inline std::string normalize(std::string text) {
    for (size_t i = 0; i < text.size(); ++i) {
        const auto ch = static_cast<unsigned char>(text[i]);
        if (ch < 128)
            text[i] = std::isalnum(ch) ? std::tolower(ch) : ' ';
        else if (ch == 0xc3 && i + 1 < text.size()) {
            auto second = static_cast<unsigned char>(text[++i]);
            if (second >= 0x80 && second <= 0x9e && second != 0x97) text[i] = char(second + 32);
        } else if (ch == 0xc5 && i + 1 < text.size()) {
            const auto next = static_cast<unsigned char>(text[++i]);
            if (next == 0xa0 || next == 0xbd) text[i] = char(next + 1);
        }
    }
    return text;
}

inline int score(const std::string &query, const std::string &title, const std::string &tags) {
    if (query.empty()) return 0;
    const auto name = normalize(title), words = normalize(tags);
    if (!name.empty() && query == name) return 10000;
    int points = 0;
    for (size_t start = 0; start < query.size();) {
        auto end = query.find(' ', start);
        auto term = query.substr(start, end - start);
        if (term.size() >= 2) {
            if (name.find(term) != std::string::npos)
                points += 3;
            else if (words.find(term) != std::string::npos)
                points += 2;
        }
        if (end == std::string::npos) break;
        start = end + 1;
    }
    return points;
}
} // namespace photoSearch
