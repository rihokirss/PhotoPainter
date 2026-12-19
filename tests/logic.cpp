#include "photo_search.h"
#include "wifi_profile.h"
#include "key_settings.h"
#include "key_button.h"
#include "delete_confirmation.h"
#include "trash.h"
#include "playback.h"
#include "greeting.h"
#include "live_input.h"
#include <cassert>
#include <cstdio>

static void checkKeyButton() {
    using Event = KeyButton::Event;
    KeyButton key;
    auto press = [&](uint32_t start, uint32_t duration) {
        assert(key.poll(start, true) == Event::None);
        assert(key.poll(start + duration - 1, true) == Event::None);
        return key.poll(start + duration, false);
    };

    assert(press(0, 34) == Event::None && !key.waiting());
    assert(press(100, 35) == Event::None && key.waiting());
    assert(key.poll(455, false) == Event::None);
    assert(key.poll(456, false) == Event::Voice);
    assert(key.releasedAt() == 135);
    assert(key.poll(500, false) == Event::None);

    // A second press can end beyond the window. Never start Live first.
    assert(press(600, 80) == Event::None);
    assert(press(1000, 150) == Event::CheckRelease);
    assert(!key.waiting() && key.poll(1600, false) == Event::None);
    assert(press(1800, 700) == Event::Clear);
    assert(press(3000, 1800) == Event::Microphones);
    assert(press(5000, 100) == Event::None);
    assert(press(5200, 2000) == Event::Microphones);
    assert(key.poll(7600, false) == Event::None);

    // Contact bounce, a competing job and millis() rollover.
    assert(press(8000, 55) == Event::None);
    assert(press(8060, 45) == Event::None);
    assert(key.poll(8500, false) == Event::Voice);
    assert(press(9000, 100) == Event::None);
    key.reset();
    assert(key.poll(10000, false) == Event::None);
    assert(press(UINT32_MAX - 100, 80) == Event::None);
    assert(press(55, 60) == Event::CheckRelease);
}

int main() {
    checkKeyButton();
    for (unsigned previous = 0; previous <= greeting::variants; ++previous) {
        for (unsigned random = 0; random < 12; ++random) {
            unsigned id = greeting::choose(random, previous);
            assert(id < greeting::variants && id != previous);
        }
    }
    const int16_t samples[]{3, 5, 7};
    for (bool connectedEarly : {false, true}) {
        greeting::Playback welcome({samples, 3});
        auto first = welcome.take(2, false);
        assert(first.count == 2 && first.samples[0] == 3 && !welcome.cue(connectedEarly));
        auto last = welcome.take(2, false);
        assert(last.count == 1 && last.samples[0] == 7);
        assert(!welcome.cue(false));
        assert(welcome.cue(true) && !welcome.cue(true));
        assert(!welcome.take(2, false).count);
    }
    greeting::Playback interrupted({samples, 3});
    assert(interrupted.take(1, false).count == 1);
    assert(!interrupted.take(1, true).count && !interrupted.cue(true));
    assert(!interrupted.take(1, false).count && !interrupted.cue(true));

    const auto validKey = [](const std::string &key) {
        return keySettings::valid(reinterpret_cast<const uint8_t *>(key.data()), key.size());
    };
    const auto demo = std::string("sk-") + std::string(24, 'x');
    assert(validKey(demo) && validKey("sk-" + std::string(297, 'x')));
    assert(!validKey("short") && !validKey("sk-" + std::string(298, 'x')));
    assert(!validKey(demo + "\r\n") && !validKey(demo + char(0)) && !validKey(demo + " "));
    assert(!keySettings::checkError(200));
    for (int code : {0, 301, 401, 403, 429, 500})
        assert(keySettings::checkError(code));
    WifiProfile profile;
    const auto parse = [&](const std::string &body) { return profile.parse(body.data(), body.size()); };
    assert(parse("Kodu võrk\nTest 123!") && !strcmp(profile.ssid, "Kodu võrk") &&
           !strcmp(profile.password, "Test 123!"));
    assert(parse(std::string(32, 'a') + "\n" + std::string(63, 'b')));
    assert(!parse(std::string(33, 'a') + "\n12345678"));
    assert(!parse("wifi\n" + std::string(64, 'b')));
    assert(!parse("wifi\n1234567") && !parse("wifi\n12345678\n") && !parse("\n123456789"));
    assert(!parse(std::string("wifi\n1234\000678", 13)));
    using namespace photoSearch;
    assert(normalize("ÕÄÖÜ ŠŽ") == "õäöü šž");
    assert(score(normalize("MÄGI"), "Lumekate", "mägi, lumi") > 0);
    assert(score(normalize("Jõuluvana"), "Jõuluvana", "") >
           score(normalize("Jõuluvana"), "Küla", "jõuluvana"));
    assert(!score(normalize(""), "Meri", "rand"));
    assert(!score(normalize("mägi"), "Meri", "rand"));
    // The same samples must get through during the greeting, a spoken
    // reply and a pause. A short I2S read must not leak the previous tail.
    for (bool quiet : {false, true}) {
        int16_t mic[]{123, -456, 321, 42};
        assert(prepareLiveInput(mic, 3, 4, InputMode::Conversation, quiet));
        assert(mic[0] == 123 && mic[1] == -456 && mic[2] == 321 && mic[3] == 0);
        for (auto mode : {InputMode::DeleteQuestion, InputMode::Finishing, InputMode::DeleteAnswer}) {
            int16_t block[]{12, -34, 56};
            const bool pass = quiet && mode == InputMode::DeleteAnswer;
            assert(prepareLiveInput(block, 3, 3, mode, quiet) == pass);
            assert(block[0] == (pass ? 12 : 0) && block[1] == (pass ? -34 : 0) &&
                   block[2] == (pass ? 56 : 0));
        }
    }
    Playback p;
    assert(p.take(0, 480, 0, false) == 0);
    assert(p.take(480, 480, 20, false) == 0);
    assert(p.take(3360, 480, 140, false) == 0);
    // A 220 ms delay between batches still leaves audio to play.
    for (unsigned i = 0; i < 12; ++i)
        assert(p.take((12 - i) * 480, 480, 240 + 20 * i, true) == 480);
    assert(p.gaps == 0);
    assert(p.take(240, 480, 480, true) == 240);
    assert(p.take(0, 480, 500, true) == 0 && p.gaps == 1);
    assert(p.take(5760, 480, 520, true) == 0);
    assert(p.take(7680, 480, 600, true) == 480);
    assert(p.take(0, 480, 920, false) == 0);
    assert(p.take(100, 480, 940, false) == 0);
    assert(p.take(100, 480, 1319, false) == 0);
    assert(p.take(100, 480, 1320, false) == 100);
    assert(p.gaps == 1);
    uint32_t id, when;
    constexpr uint32_t now = 1800000000;
    assert(trash::parse(trash::name(42, now).c_str(), id, when) && id == 42 && when == now);
    for (const char *bad : {"42.jpg", "42.1800000000.trash.bak", "042.1800000000.trash", "0.1800000000.trash",
                            "1.0.trash", "42.999999999999.trash"})
        assert(!trash::parse(bad, id, when));
    assert(!trash::expired(now, 0) && !trash::expired(now, now - 1));
    assert(!trash::expired(now, now + trash::retention - 1));
    assert(trash::expired(now, now + trash::retention));
    using Decision = DeleteConfirmation::Decision;
    DeleteConfirmation c;
    c.input("Näita eelmist pilti", 0);
    assert(!c.begin(100));
    c.input("Kustuta praegune foto. Jah!", 200);
    assert(c.begin(300));
    assert(!c.arm(400));
    c.input("jah", 500);
    c.output("Kas tõstan foto „Sügis“ prügikasti ja näitan eelmist fotot?");
    assert(c.arm(600));
    assert(c.decision(2500) == Decision::Waiting);
    assert(c.decision(26000) == Decision::Cancel);
    for (auto answer : {"ei", "jah?", "Jah, ei", "jah, aga oota", "ära kustuta"}) {
        auto decline = c;
        decline.input(answer, 2600);
        assert(decline.decision(4000) == Decision::Cancel);
    }
    c.input("Jah", 2700);
    assert(c.decision(3100) == Decision::Waiting);
    assert(c.decision(4100) == Decision::Confirm);
    c.input(", kustuta.", 4200);
    assert(c.decision(5600) == Decision::Confirm);
    c.input(" Ei!", 5700);
    assert(c.decision(7200) == Decision::Cancel);
    puts("Search, playout, duplex input, voice confirmation and retention tests passed");
}
