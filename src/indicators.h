#pragma once
#include <stdint.h>

namespace indicators {
enum class Charge { Unknown, Battery, NoBattery, Charging, Full, Idle };
enum class Mode { Off, Red, Green, Full, Low, Error, Work, Setup, Confirm };
enum class Color { Off, Red, Green };

// AXP2101 REG00 (VBUS good, battery present) and REG01 (current direction,
// charger phase). A percentage or a stopped charger alone cannot confirm full.
inline Charge decode(int status, int charger) {
    if (status < 0) return Charge::Unknown;
    if (!(status & 0x08)) return (status & 0x20) ? Charge::NoBattery : Charge::Unknown;
    if (!(status & 0x20)) return Charge::Battery;
    if (charger < 0) return Charge::Unknown;
    const int direction = (charger >> 5) & 3, phase = charger & 7;
    if (direction == 3 || phase > 5) return Charge::Unknown;
    if (direction == 1) return phase <= 3 ? Charge::Charging : Charge::Unknown;
    if (direction == 0 && phase == 4) return Charge::Full;
    return Charge::Idle;
}

inline const char *name(Charge state) {
    switch (state) {
    case Charge::Battery: return "battery";
    case Charge::NoBattery: return "noBattery";
    case Charge::Charging: return "charging";
    case Charge::Full: return "full";
    case Charge::Idle: return "idle";
    default: return "unknown";
    }
}

inline Mode idle(Charge charge, int percent, bool quiet, bool error, uint32_t errorAge) {
    if (error && errorAge < (quiet ? 3000u : 10000u)) return Mode::Error;
    if (quiet) return Mode::Off;
    if (charge == Charge::Charging) return Mode::Red;
    if (charge == Charge::Full) return Mode::Full;
    if (charge == Charge::Battery && percent >= 0 && percent <= 15) return Mode::Low;
    return Mode::Off;
}

inline Color color(Mode mode, uint32_t elapsed) {
    switch (mode) {
    case Mode::Red: return Color::Red;
    case Mode::Green: return Color::Green;
    case Mode::Full: return elapsed % 3000 < 200 ? Color::Green : Color::Off;
    case Mode::Low: return elapsed % 3000 < 200 ? Color::Red : Color::Off;
    case Mode::Error: return elapsed % 300 < 150 ? Color::Red : Color::Off;
    case Mode::Work: return elapsed % 800 < 400 ? Color::Green : Color::Off;
    case Mode::Setup: return elapsed % 1600 < 800 ? Color::Green : Color::Off;
    case Mode::Confirm: return elapsed % 300 < 150 ? Color::Green : Color::Off;
    default: return Color::Off;
    }
}

constexpr uint8_t shortPress = 1u << 3, usbInsert = 1u << 7;
constexpr uint8_t wakeMask = shortPress | usbInsert;
inline const char *wakeName(int irq) {
    if (irq >= 0 && (irq & shortPress)) return "PWR";
    if (irq >= 0 && (irq & usbInsert)) return "USB";
    return "PMIC";
}
} // namespace indicators
