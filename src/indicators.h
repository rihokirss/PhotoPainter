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

// Display tolerance only. Never feed an estimate into OTA or charge control.
struct ChargeDisplay {
    bool nearFull = false, waiting = false, confirmed = false;
    uint32_t observed = 0, previous = 0, lastFull = 0;

    // Return true only when a new observation should be persisted.
    bool sample(Charge state, int percent, uint32_t now, uint32_t epoch) {
        const bool full = state == Charge::Full;
        if (state == Charge::Charging || state == Charge::Battery || state == Charge::NoBattery)
            confirmed = false;
        const bool save = full && !confirmed && epoch >= 1700000000u;
        if (save) {
            lastFull = epoch;
            confirmed = true;
        }

        // Pause during long blocking operations such as a display refresh.
        const uint32_t elapsed = now - previous;
        previous = now;
        if (full || (state == Charge::Charging && percent == 100))
            nearFull = true;
        else if (state != Charge::Charging || percent < 98 || percent > 100)
            nearFull = false;

        const bool counting = state == Charge::Charging && percent == 99 && !nearFull;
        if (!counting)
            observed = 0;
        else if (waiting && elapsed <= 15000)
            observed += elapsed;
        if (observed >= 15u * 60000) nearFull = true;
        waiting = counting && !nearFull;
        return save;
    }
};

inline int terminationMa(int reg) {
    if (reg < 0 || (reg & 15) > 8) return -1;
    return (reg & 15) * 25;
}

inline int voltageMv(int high, int low) {
    if (high < 0 || low < 0) return -1;
    const int mv = ((high & 0x3f) << 8) | low;
    return mv > 0 && mv <= 5000 ? mv : -1;
}

inline Mode idle(Charge charge, int percent, bool quiet, bool error, uint32_t errorAge,
                 bool nearFull = false) {
    if (error && errorAge < (quiet ? 3000u : 10000u)) return Mode::Error;
    if (quiet) return Mode::Off;
    if (charge == Charge::Charging) return nearFull ? Mode::Full : Mode::Red;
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
