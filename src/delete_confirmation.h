#pragma once
#include "photo_search.h"
#include <cstdint>

// Owned by the WebSocket reader. A tool can only ask the question. Accept
// a separate, exact spoken reply after the question has played through.
class DeleteConfirmation {
  public:
    enum class Decision { Waiting, Cancel, Confirm };
    bool pending() const { return asked; }
    void input(const char *delta, uint32_t now) {
        if (!asked) {
            request += delta;
            if (request.size() > 400) request.erase(0, request.size() - 400);
        } else if (armed) {
            if (answer.size() < 100) answer += delta;
            received = now;
        }
    }
    bool begin(uint32_t now) {
        const auto text = photoSearch::normalize(request);
        if (asked || !mentionsRemoval(text)) return false;
        asked = true;
        started = now;
        return true;
    }
    void output(const char *delta) {
        if (!asked || armed || question.size() > 600) return;
        question += delta;
    }
    bool arm(uint32_t now) {
        if (!asked || armed || now - started >= 15000) return false;
        const auto text = photoSearch::normalize(question);
        if (!mentionsRemoval(text) ||
            (text.find("kas ") == std::string::npos && question.find('?') == std::string::npos))
            return false;
        armed = true;
        return true;
    }
    Decision decision(uint32_t now) const {
        if (!asked) return Decision::Waiting;
        if (now - started >= 25000) return Decision::Cancel;
        if (!armed || answer.empty() || now - received < 1300) return Decision::Waiting;
        if (answer.find('?') != std::string::npos) return Decision::Cancel;
        const auto text = photoSearch::normalize(answer);
        const auto first = text.find_first_not_of(' ');
        if (first == std::string::npos) return Decision::Cancel;
        const auto words = text.substr(first, text.find_last_not_of(' ') - first + 1);
        return (words == "jah" || words == "jah kustuta" || words == "jah  kustuta") ? Decision::Confirm
                                                                                     : Decision::Cancel;
    }

  private:
    static bool mentionsRemoval(const std::string &text) {
        return text.find("kustut") != std::string::npos || text.find("prügikast") != std::string::npos ||
               text.find("eemalda") != std::string::npos;
    }
    bool asked = false, armed = false;
    uint32_t started = 0, received = 0;
    std::string request, question, answer;
};
