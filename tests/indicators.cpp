#include "indicators.h"
#include <cassert>
#include <cstring>

int main() {
    using namespace indicators;
    assert(decode(-1, -1) == Charge::Unknown);
    assert(decode(0, 4) == Charge::Unknown);
    assert(decode(0x20, 4) == Charge::NoBattery);
    assert(decode(0x08, 4) == Charge::Battery);
    assert(decode(0x28, -1) == Charge::Unknown);
    for (int phase = 0; phase <= 3; ++phase) {
        assert(decode(0x28, 0x30 | phase) == Charge::Charging);
        assert(decode(0x28, 0x10 | phase) == Charge::Idle);
    }
    assert(decode(0x28, 0x14) == Charge::Full);
    assert(decode(0x28, 0x15) == Charge::Idle);
    assert(decode(0x28, 0x54) == Charge::Idle);
    assert(decode(0x28, 0x34) == Charge::Unknown);
    assert(decode(0x28, 0x74) == Charge::Unknown);
    assert(decode(0x28, 0x16) == Charge::Unknown);
    assert(!strcmp(name(decode(0x28, 0x32)), "charging"));
    assert(!strcmp(name(decode(0x28, 0x14)), "full"));

    assert(idle(Charge::Charging, 100, false, false, 0) == Mode::Red);
    assert(idle(Charge::Idle, 100, false, false, 0) == Mode::Off);
    assert(idle(Charge::Unknown, 0, false, false, 0) == Mode::Off);
    assert(idle(Charge::Battery, -1, false, false, 0) == Mode::Off);
    assert(idle(Charge::Battery, 16, false, false, 0) == Mode::Off);
    assert(idle(Charge::Battery, 15, false, false, 0) == Mode::Low);
    assert(idle(Charge::Battery, 0, true, false, 0) == Mode::Off);
    assert(idle(Charge::Full, 99, false, true, 9999) == Mode::Error);
    assert(idle(Charge::Full, 99, false, true, 10000) == Mode::Full);
    assert(idle(Charge::Charging, 45, true, true, 2999) == Mode::Error);
    assert(idle(Charge::Charging, 45, true, true, 3000) == Mode::Off);
    assert(idle(Charge::Full, 100, true, false, 0) == Mode::Off);

    assert(color(Mode::Off, 0) == Color::Off);
    assert(color(Mode::Green, 9999) == Color::Green);
    assert(color(Mode::Red, 9999) == Color::Red);
    assert(color(Mode::Full, 199) == Color::Green && color(Mode::Full, 200) == Color::Off);
    assert(color(Mode::Full, 2999) == Color::Off && color(Mode::Full, 3000) == Color::Green);
    assert(color(Mode::Low, 199) == Color::Red && color(Mode::Low, 200) == Color::Off);
    assert(color(Mode::Error, 149) == Color::Red && color(Mode::Error, 150) == Color::Off);
    assert(color(Mode::Confirm, 150) == Color::Off && color(Mode::Confirm, 300) == Color::Green);
    assert(color(Mode::Work, 399) == Color::Green && color(Mode::Work, 400) == Color::Off);
    assert(color(Mode::Setup, 799) == Color::Green && color(Mode::Setup, 800) == Color::Off);

    static_assert(wakeMask == 0x88, "Allow only VBUS insertion and a short PWR press");
    assert(!strcmp(wakeName(0x80), "USB") && !strcmp(wakeName(0x08), "PWR"));
    assert(!strcmp(wakeName(0x88), "PWR"));
    assert(!strcmp(wakeName(-1), "PMIC") && !strcmp(wakeName(0x40), "PMIC"));
}
