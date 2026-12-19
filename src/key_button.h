#pragma once
#include <stdint.h>

// Only the idle screen uses these gestures. Live and Wi-Fi setup handle KEY
// directly, so stopping a conversation or confirming Wi-Fi stays immediate.
class KeyButton {
  public:
    enum class Event { None, Voice, CheckRelease, Microphones, Clear };
    bool waiting() const { return pending && !down; }
    uint32_t releasedAt() const { return released; }
    void reset() { pending = down = false; }

    Event poll(uint32_t now, bool pressed) {
        if (pressed) {
            if (!down) {
                // Measure the gap to the second press, not its release.
                // A bouncing contact resumes the original hold.
                if (pending && now - released < minPress) {
                    pending = false;
                } else {
                    if (pending && now - released > gap) pending = false;
                    started = now;
                }
                down = true;
            }
            return Event::None;
        }
        if (down) {
            down = false;
            const uint32_t duration = now - started;
            if (duration >= 700) {
                pending = false;
                return duration >= 1800 ? Event::Microphones : Event::Clear;
            }
            if (duration >= minPress) {
                if (pending) {
                    pending = false;
                    return Event::CheckRelease;
                }
                pending = true;
                released = now;
            }
        }
        if (pending && now - released > gap) {
            pending = false;
            return Event::Voice;
        }
        return Event::None;
    }

  private:
    static constexpr uint32_t minPress = 35, gap = 320;
    uint32_t started = 0, released = 0;
    bool down = false, pending = false;
};
