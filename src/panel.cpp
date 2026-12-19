#include "panel.h"
#include "board.h"

#include <SPI.h>
#include <initializer_list>

namespace {
constexpr int dcPin = 8;
constexpr int csPin = 9;
constexpr int clockPin = 10;
constexpr int mosiPin = 11;
constexpr int resetPin = 12;
constexpr int busyPin = 13;

void command(uint8_t opcode, std::initializer_list<uint8_t> arguments = {}) {
    SPI.beginTransaction(SPISettings(10000000, MSBFIRST, SPI_MODE0));
    digitalWrite(dcPin, LOW);
    digitalWrite(csPin, LOW);
    SPI.transfer(opcode);
    digitalWrite(csPin, HIGH);
    if (arguments.size()) {
        digitalWrite(dcPin, HIGH);
        digitalWrite(csPin, LOW);
        for (const uint8_t value : arguments)
            SPI.transfer(value);
        digitalWrite(csPin, HIGH);
    }
    SPI.endTransaction();
}

bool waitReady(uint32_t timeout) {
    // BUSY is active low. Allow time for it to assert after a command.
    delay(15);
    const uint32_t started = millis();
    while (digitalRead(busyPin) == LOW) {
        if (millis() - started >= timeout) {
            Serial.printf("EPD BUSY timeout after %u ms\n", timeout);
            return false;
        }
        delay(10);
    }
    return true;
}

uint8_t pixel(const uint8_t *frame, size_t index) {
    const uint8_t packed = frame[index / 2];
    return (index & 1) ? packed & 15 : packed >> 4;
}

void sendFrame(const uint8_t *frame, bool flipped, bool wide) {
    uint8_t row[panel::height / 2];
    command(0x10);
    SPI.beginTransaction(SPISettings(10000000, MSBFIRST, SPI_MODE0));
    digitalWrite(dcPin, HIGH);
    digitalWrite(csPin, LOW);
    for (int y = 0; y < panel::width; ++y) {
        for (int x = 0; x < panel::height; x += 2) {
            const auto first = panel::sourcePixel(x, y, wide, flipped);
            const auto next = panel::sourcePixel(x + 1, y, wide, flipped);
            row[x / 2] = (pixel(frame, first) << 4) | pixel(frame, next);
        }
        SPI.writeBytes(row, sizeof(row));
    }
    digitalWrite(csPin, HIGH);
    SPI.endTransaction();
}

bool refresh(const uint8_t *frame, bool flipped, bool wide) {
    digitalWrite(resetPin, HIGH);
    delay(50);
    digitalWrite(resetPin, LOW);
    delay(20);
    digitalWrite(resetPin, HIGH);
    delay(50);
    if (!waitReady(3000)) return false;
    delay(50);

    // Spectra 6 initialization from the Waveshare PhotoPainter display BSP.
    command(0xAA, {0x49, 0x55, 0x20, 0x08, 0x09, 0x18});
    command(0x01, {0x3F});
    command(0x00, {0x5F, 0x69});
    command(0x03, {0x00, 0x54, 0x00, 0x44});
    command(0x05, {0x40, 0x1F, 0x1F, 0x2C});
    command(0x06, {0x6F, 0x1F, 0x17, 0x49});
    command(0x08, {0x6F, 0x1F, 0x1F, 0x22});
    command(0x30, {0x03});
    command(0x50, {0x3F});
    command(0x60, {0x02, 0x00});
    command(0x61, {0x03, 0x20, 0x01, 0xE0});
    command(0x84, {0x01});
    command(0xE3, {0x2F});
    command(0x04);
    if (!waitReady(4000)) return false;

    sendFrame(frame, flipped, wide);
    // The PhotoPainter BSP issues POWER_ON again after writing display RAM.
    command(0x04);
    if (!waitReady(4000)) return false;
    command(0x06, {0x6F, 0x1F, 0x17, 0x49});
    command(0x12, {0x00});
    const uint32_t started = millis();
    while (digitalRead(busyPin) == HIGH) {
        if (millis() - started >= 1000) {
            Serial.println("Display did not acknowledge refresh");
            return false;
        }
        delay(1);
    }
    if (!waitReady(75000)) return false;
    command(0x02, {0x00});
    if (!waitReady(4000)) return false;
    command(0x07, {0xA5});
    return true;
}
} // namespace

void panel::begin() {
    pinMode(dcPin, OUTPUT);
    pinMode(csPin, OUTPUT);
    digitalWrite(csPin, HIGH);
    pinMode(resetPin, OUTPUT);
    digitalWrite(resetPin, LOW);
    pinMode(busyPin, INPUT_PULLUP);
    SPI.begin(clockPin, -1, mosiPin, -1);
}

bool panel::display(const uint8_t *frame, bool flipped, bool wide) {
    if (!panelSupplyReady()) return false;
    if (refresh(frame, flipped, wide)) return true;
    digitalWrite(resetPin, LOW);
    return false;
}
