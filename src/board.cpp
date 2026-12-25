#include "audio_io.h"
#include "board.h"
#include "voice_dsp.h"
#include <Wire.h>
#include <driver/i2s.h>
#include <driver/rtc_io.h>
#include <esp_sleep.h>

namespace {
constexpr int amplifier = 7;
int initialAudio = -1, initialPanel = -1;
bool axp2101 = false;

// Only this driver owns the two active-low LEDs. The timer never touches I2C.
// Changing modes synchronously prevents a stale blink from masking the microphone.
portMUX_TYPE lampLock = portMUX_INITIALIZER_UNLOCKED;
indicators::Mode lampMode = indicators::Mode::Off;
indicators::Color lampColor = indicators::Color::Off;
uint32_t lampStart = 0;
TimerHandle_t lampTimer = nullptr;

void drawLights(uint32_t now) {
    const auto next = indicators::color(lampMode, now - lampStart);
    if (next == lampColor) return;
    if (lampColor == indicators::Color::Green) digitalWrite(greenPin, HIGH);
    if (lampColor == indicators::Color::Red) digitalWrite(redPin, HIGH);
    if (next == indicators::Color::Green) digitalWrite(greenPin, LOW);
    if (next == indicators::Color::Red) digitalWrite(redPin, LOW);
    lampColor = next;
}

int readReg(uint8_t addr, uint8_t reg) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    if (Wire.endTransmission(false) || Wire.requestFrom(addr, uint8_t(1)) != 1) return -1;
    return Wire.read();
}

bool writeReg(uint8_t addr, uint8_t reg, uint8_t value) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission() == 0;
}

// PhotoPainter with the AXP2101 register map: ALDO3 supplies the codecs, ALDO4 the e-paper.
// Match Waveshare's 3.3 V settings after a cold start, preserving reserved bits.
bool configureRail(uint8_t reg, int &initial) {
    if (readReg(0x34, 3) != 0x4a) return false;
    int value = readReg(0x34, reg);
    if (value < 0) return false;
    if (initial < 0) initial = 500 + 100 * (value & 31);
    constexpr int target = (3300 - 500) / 100;
    if ((value & 31) != target && !writeReg(0x34, reg, (value & 0xe0) | target)) return false;
    const int enabled = readReg(0x34, 0x90);
    return enabled >= 0 && (enabled & (1 << (reg - 0x92))) && (readReg(0x34, reg) & 31) == target;
}

// PWR is wired to the PMIC. R62 routes its active-low IRQ to GPIO21.
// Only change IRQ notification masks, never long-press or power-rail settings.
constexpr gpio_num_t powerIrqPin = GPIO_NUM_21;
using indicators::wakeMask;
constexpr uint8_t irqEnable = 0x40, keyStatus = 0x49;
RTC_DATA_ATTR uint8_t savedIrqs[3];
RTC_DATA_ATTR bool restoreIrqs = false;
const char *wakeReason = "startup";

void restorePowerIrqs() {
    if (!restoreIrqs) return;
    bool ok = true;
    for (unsigned i = 0; i < sizeof(savedIrqs); ++i)
        if (!writeReg(0x34, irqEnable + i, savedIrqs[i])) ok = false;
    restoreIrqs = !ok;
}

bool armPowerWake() {
    if (readReg(0x34, 3) != 0x4a || !esp_sleep_is_valid_wakeup_gpio(powerIrqPin)) return false;
    restorePowerIrqs();
    if (restoreIrqs) return false;
    for (unsigned i = 0; i < sizeof(savedIrqs); ++i) {
        const int value = readReg(0x34, irqEnable + i);
        if (value < 0) return false;
        savedIrqs[i] = value;
    }
    restoreIrqs = true;
    // Keep unrelated events (e.g. changes in charge level) from waking Wi-Fi.
    constexpr uint8_t masks[] = {0, wakeMask, 0};
    for (unsigned i = 0; i < sizeof(masks); ++i) {
        if (!writeReg(0x34, irqEnable + i, masks[i]) || readReg(0x34, irqEnable + i) != masks[i])
            return false;
    }
    if (!writeReg(0x34, keyStatus, wakeMask)) return false; // W1C stale PWR and VBUS events.
    delay(5);
    if (digitalRead(powerIrqPin) == LOW) return false; // Avoid an immediate wake loop.
    return esp_sleep_enable_ext1_wakeup(1ULL << powerIrqPin, ESP_EXT1_WAKEUP_ANY_LOW) == ESP_OK;
}

bool checkWord(const uint8_t *word) {
    uint8_t crc = 0xff;
    for (int i = 0; i < 2; i++) {
        crc ^= word[i];
        for (int bit = 0; bit < 8; bit++)
            crc = (crc << 1) ^ ((crc & 128) ? 0x31 : 0);
    }
    return crc == word[2];
}
} // namespace

void setLights(indicators::Mode mode) {
    using indicators::Mode;
    if (!lampTimer && mode != Mode::Green && mode != Mode::Red) mode = Mode::Off;
    portENTER_CRITICAL(&lampLock);
    if (lampMode != mode) {
        lampMode = mode;
        lampStart = millis();
        drawLights(lampStart);
    }
    portEXIT_CRITICAL(&lampLock);
}

bool panelSupplyReady() {
    return configureRail(0x95, initialPanel);
}

void printSupply() {
    Serial.printf("ALDO3/4 boot mV %d/%d, now %d/%d\n", initialAudio, initialPanel,
                  500 + (readReg(0x34, 0x94) & 31) * 100, 500 + (readReg(0x34, 0x95) & 31) * 100);
}

const char *boardWakeReason() {
    return wakeReason;
}

void enableButtonWake() {
    // KEY remains independent even if the PMIC or its interrupt line fails.
    esp_sleep_enable_ext0_wakeup(GPIO_NUM_4, LOW);
    if (!armPowerWake()) {
        restorePowerIrqs();
        Serial.println("Sleep: KEY only");
    }
}

void boardBegin() {
    const auto cause = esp_sleep_get_wakeup_cause();
    if (cause == ESP_SLEEP_WAKEUP_EXT0 || cause == ESP_SLEEP_WAKEUP_EXT1 || cause == ESP_SLEEP_WAKEUP_TIMER) {
        rtc_gpio_deinit(GPIO_NUM_4);
        rtc_gpio_deinit(powerIrqPin);
        wakeReason = cause == ESP_SLEEP_WAKEUP_TIMER  ? "timer"
                     : cause == ESP_SLEEP_WAKEUP_EXT0 ? "KEY"
                                                      : "PMIC";
    }
    pinMode(powerIrqPin, INPUT_PULLUP);
    pinMode(keyPin, INPUT_PULLUP);
    pinMode(bootPin, INPUT_PULLUP);
    for (int pin : {redPin, greenPin, amplifier}) {
        pinMode(pin, OUTPUT);
        digitalWrite(pin, pin == amplifier ? LOW : HIGH);
    }
    lampTimer = xTimerCreate("lamps", pdMS_TO_TICKS(50), pdTRUE, nullptr, [](TimerHandle_t) {
        portENTER_CRITICAL(&lampLock);
        drawLights(millis());
        portEXIT_CRITICAL(&lampLock);
    });
    if (lampTimer && xTimerStart(lampTimer, portMAX_DELAY) != pdPASS) lampTimer = nullptr;
    Wire.begin(47, 48, 400000);
    Serial.printf("RAM %u, flash %u, I2C:", ESP.getPsramSize(), ESP.getFlashChipSize());
    for (uint8_t addr = 8; addr < 120; addr++) {
        Wire.beginTransmission(addr);
        if (!Wire.endTransmission()) Serial.printf(" %02x", addr);
    }
    Serial.printf(" PMIC=%02x LDO=%02x\n", readReg(0x34, 3), readReg(0x34, 0x90));
    axp2101 = readReg(0x34, 3) == 0x4a;
    if (axp2101) {
        if (cause == ESP_SLEEP_WAKEUP_EXT1) {
            const int irq = readReg(0x34, keyStatus);
            wakeReason = indicators::wakeName(irq);
            if (irq >= 0 && (irq & wakeMask)) writeReg(0x34, keyStatus, irq & wakeMask);
        }
        restorePowerIrqs();
        configureRail(0x94, initialAudio);
        panelSupplyReady();
        delay(60);
        printSupply();
        int detection = readReg(0x34, 0x68);
        if (detection >= 0 && !(detection & 1)) writeReg(0x34, 0x68, detection | 1);
    }
}

void readPower(Readings &r) {
    if (!axp2101) axp2101 = readReg(0x34, 3) == 0x4a;
    const int power = axp2101 ? readReg(0x34, 0x00) : -1;
    const bool present = power >= 0 && (power & 0x08);
    r.usb = power >= 0 && (power & 0x20);
    const int charger = present && r.usb ? readReg(0x34, 0x01) : -1;
    r.charge = indicators::decode(power, charger);
    r.phase = charger >= 0 && (charger & 7) <= 5 ? charger & 7 : -1;
    if (!present) r.batteryMv = -1;
    const int percent = present ? readReg(0x34, 0xa4) : -1;
    r.battery = percent >= 0 && percent <= 100 ? percent : -1;
}

Readings measure() {
    Readings r;
    readPower(r);
    if (axp2101) {
        r.termination = readReg(0x34, 0x63);
        const int channels = readReg(0x34, 0x30);
        if (channels >= 0 && (channels & 1) && (r.battery >= 0 || r.phase >= 0)) {
            // Read both bytes in one transaction so a conversion cannot split the sample.
            Wire.beginTransmission(0x34);
            Wire.write(0x34);
            if (!Wire.endTransmission(false) && Wire.requestFrom(uint8_t(0x34), uint8_t(2)) == 2) {
                const int high = Wire.read();
                r.batteryMv = indicators::voltageMv(high, Wire.read());
            }
        }
    }
    if (!writeReg(0x70, 0x35, 0x17)) return r;
    delay(2);
    if (writeReg(0x70, 0x78, 0x66)) {
        delay(20);
        uint8_t data[6];
        if (Wire.requestFrom(uint8_t(0x70), uint8_t(6)) == 6 && Wire.readBytes(data, 6) == 6 &&
            checkWord(data) && checkWord(data + 3)) {
            r.temperature = (data[0] * 256 + data[1]) * 175.f / 65536 - 45;
            r.humidity = (data[3] * 256 + data[4]) * 100.f / 65536;
        }
    }
    writeReg(0x70, 0xb0, 0x98);
    return r;
}

namespace {
using audio::TdmFrame;
TdmFrame rx[480], tx[480];
VoiceInput inputBlock[480];
audio::SpeakerDynamics limiter;
uint32_t processingUs;

size_t readAudio(size_t count) {
    size_t bytes = 0;
    count = std::min(count, size_t(480));
    if (i2s_read(I2S_NUM_0, rx, count * sizeof(TdmFrame), &bytes, pdMS_TO_TICKS(40)) != ESP_OK) return 0;
    return bytes / sizeof(TdmFrame);
}
} // namespace

bool audioBegin(bool enhance) {
    if (!configureRail(0x94, initialAudio)) return false;
    i2s_config_t config{};
    config.mode = i2s_mode_t(I2S_MODE_MASTER | I2S_MODE_RX | I2S_MODE_TX);
    config.sample_rate = 24000;
    config.bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT;
    config.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
    config.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    config.dma_buf_count = 8;
    config.dma_buf_len = 240;
    config.tx_desc_auto_clear = true;
    config.mclk_multiple = I2S_MCLK_MULTIPLE_256;
    if (i2s_driver_install(I2S_NUM_0, &config, 0, nullptr) != ESP_OK) return false;
    i2s_pin_config_t pins{};
    pins.mck_io_num = 14;
    pins.bck_io_num = 15;
    pins.ws_io_num = 16;
    pins.data_out_num = 17;
    pins.data_in_num = 18;
    bool ok = i2s_set_pin(I2S_NUM_0, &pins) == ESP_OK;
    constexpr uint8_t slaveMode = 0x10;
    const uint8_t adc[][2] = {{0, 0xff},    {0, 0x41},    {1, 0x3f},    {9, 0x30},    {10, 0x30},
                              {0x23, 0x2a}, {0x22, 0x0a}, {0x20, 0x0a}, {0x21, 0x2a}, {0x08, slaveMode},
                              {0x40, 0x43}, {0x41, 0x70}, {0x42, 0x70}, {7, 0x20},    {2, 0xc1},
                              {4, 1},       {5, 0},       {0x11, 0x60}, {0x12, 2},    {1, 0x20},
                              {6, 0},       {0x47, 8},    {0x48, 8},    {0x49, 8},    {0x4b, 0},
                              {0x4c, 0},    {0x45, 0x10}, {0x46, 0},    {0x43, 0x1c}, {0x44, 0x1c},
                              {0, 0x71},    {0, 0x41}};
    // Hardware DRC can mute the DAC after silence. Clear it explicitly on
    // warm boots too. Compress before I2S and retain the 100% DAC setting.
    const uint8_t dac[][2] = {
        {0x44, 8},    {0x44, 8},    {1, 0x30},    {2, 0},       {3, 0x10},    {4, 0x10},    {5, 0},
        {0x0b, 0},    {0x0c, 0},    {0x10, 0x1f}, {0x11, 0x7f}, {0, 0x80},    {1, 0x3f},    {2, 0},
        {6, 3},       {7, 0},       {8, 0xff},    {9, 0x0c},    {0x0a, 0x4c}, {0x13, 0x10}, {0x1b, 0x0a},
        {0x1c, 0x6a}, {0x44, 0x58}, {0x17, 0xbf}, {0x0e, 2},    {0x12, 0},    {0x14, 0x1a}, {0x0d, 1},
        {0x15, 0x40}, {0x37, 0x08}, {0x45, 0},    {0x31, 0},    {0x35, 0x00}, {0x34, 0x00}, {0x32, 0xff}};
    for (const auto &reg : adc)
        ok &= writeReg(0x40, reg[0], reg[1]);
    for (const auto &reg : dac)
        ok &= writeReg(0x18, reg[0], reg[1]);
    ok &= readReg(0x40, 0x08) == slaveMode;
    ok &= readReg(0x40, 0x12) == 2 && readReg(0x40, 0x45) == 0x10;
    ok &= readReg(0x18, 0x34) == 0 && readReg(0x18, 0x32) == 0xff;
    if (!ok) {
        Serial.println("Audio codec config failed");
        audioEnd();
        return false;
    }
    if (enhance && !beginVoiceDsp()) Serial.println("DSP unavailable, using stereo fallback");
    limiter = audio::SpeakerDynamics{};
    i2s_zero_dma_buffer(I2S_NUM_0);
    digitalWrite(amplifier, HIGH);
    delay(80);
    return true;
}

void audioEnd() {
    digitalWrite(amplifier, LOW);
    endVoiceDsp();
    writeReg(0x40, 0x4b, 0xff);
    writeReg(0x40, 0x4c, 0xff);
    writeReg(0x40, 1, 0x7f);
    writeReg(0x40, 6, 7);
    writeReg(0x18, 0x32, 0);
    writeReg(0x18, 0x0d, 0xfc);
    i2s_driver_uninstall(I2S_NUM_0);
    memset(rx, 0, sizeof(rx));
    memset(tx, 0, sizeof(tx));
    memset(inputBlock, 0, sizeof(inputBlock));
}

MicReport micReport;
namespace {
// Histogram of block RMS levels (dBFS). No audio or transcripts retained.
struct MicMeter {
    uint32_t hist[3][97]{};
    int peak[3]{};
    uint32_t blocks = 0, clipped[2]{};
    double cross = 0, power[2]{};
    bool enabled = false;

    void add(int c, int high, float energy, size_t count) {
        peak[c] = std::max(peak[c], high);
        const int below = lroundf(10.f * log10f(1073741824.f / std::max(0.25f, energy / count)));
        ++hist[c][constrain(below, 0, 96)];
    }
    int level(int c, unsigned percent) const {
        uint32_t sum = 0;
        for (int n = 96; n >= 0; --n) {
            sum += hist[c][n];
            if (sum * 100 >= blocks * percent) return -n;
        }
        return 0;
    }
} meter;
struct MicStats {
    float level[2]{};
    float previous[2]{}, filtered[2]{};
    float gain = 12;
    int channel = 0;
} micStats;
} // namespace

void startMicMeter() {
    meter = MicMeter{};
    micReport = MicReport{};
    for (int c = 0; c < 2; ++c)
        micReport.gain[c] = readReg(0x40, 0x43 + c);
    meter.enabled = true;
}

void finishMicMeter() {
    meter.enabled = false;
    micReport.blocks = meter.blocks;
    micReport.dsp = voiceDspActive();
    for (int c = 0; c < 3; ++c) {
        micReport.quiet[c] = meter.level(c, 10);
        micReport.loud[c] = meter.level(c, 90);
        micReport.peak[c] = meter.peak[c];
        if (c < 2) micReport.clipped[c] = meter.clipped[c];
    }
    const double norm = sqrt(meter.power[0] * meter.power[1]);
    if (norm > 0) micReport.correlation = lround(100 * meter.cross / norm);
}

void resetMicStats() {
    micStats = MicStats{};
}

static size_t readVoiceBlock(int16_t *samples, bool reference) {
    const size_t count = readAudio(480);
    const uint32_t start = micros();
    if (!count) return 0;
    auto &m = micStats;
    int peak[2]{};
    float energy[2]{};
    for (size_t i = 0; i < count; ++i) {
        inputBlock[i].reference = reference ? rx[i].reference() : 0;
        for (int c = 0; c < 2; ++c) {
            // Remove DC and low-frequency handling noise, cutoff about 95 Hz.
            float input = rx[i].mic(c);
            if (meter.enabled && fabsf(input) >= 32760) ++meter.clipped[c];
            float out = input - m.previous[c] + 0.975f * m.filtered[c];
            m.previous[c] = input;
            m.filtered[c] = out;
            int value = constrain(int(out), -32767, 32767);
            inputBlock[i].mic[c] = value;
            peak[c] = std::max(peak[c], abs(value));
            energy[c] += float(value * value);
        }
    }
    for (int c = 0; c < 2; ++c) {
        const float rms = sqrtf(energy[c] / count);
        m.level[c] = m.level[c] * 0.9f + rms * 0.1f;
        if (meter.enabled) {
            meter.add(c, peak[c], energy[c], count);
            meter.power[c] += energy[c];
        }
    }
    bool processed = false;
    if (voiceDspActive()) {
        // A short DMA read must not disable echo control for the entire call.
        std::fill(inputBlock + count, inputBlock + 480, VoiceInput{});
        processed = processVoice(inputBlock, samples);
        if (!processed) {
            Serial.println("DSP stopped, using stereo fallback");
            endVoiceDsp();
        }
    }
    if (!processed) {
        // A microphone may be obstructed by the frame. Use hysteresis so the
        // selected channel does not flap between successive 20 ms blocks.
        if (m.level[1 - m.channel] > m.level[m.channel] * 1.6f + 5) m.channel = 1 - m.channel;
        const int c = m.channel;
        const float target = std::min(22.0f, 23000.f / std::max(peak[c], 1));
        m.gain = std::min(target, m.gain + 0.35f);
        for (size_t i = 0; i < count; ++i)
            samples[i] = int16_t(inputBlock[i].mic[c] * m.gain);
    }
    if (meter.enabled) {
        float total = 0, cross = 0;
        int high = 0;
        for (size_t i = 0; i < count; ++i) {
            cross += float(inputBlock[i].mic[0]) * inputBlock[i].mic[1];
            total += float(samples[i]) * samples[i];
            high = std::max(high, abs(int(samples[i])));
        }
        meter.add(2, high, total, count);
        meter.cross += cross;
        ++meter.blocks;
    }
    processingUs = micros() - start;
    return count;
}

uint32_t lastProcessingUs() {
    return processingUs;
}

size_t recordMono(int16_t (&samples)[480]) {
    return readVoiceBlock(samples, true);
}

void speakMono(const int16_t *samples, size_t count) {
    while (count) {
        const size_t n = std::min(count, size_t(480));
        limiter.encode(samples, n, tx);
        size_t bytes = 0;
        if (i2s_write(I2S_NUM_0, tx, n * sizeof(TdmFrame), &bytes, pdMS_TO_TICKS(60)) != ESP_OK ||
            bytes < sizeof(TdmFrame))
            return;
        samples += bytes / sizeof(TdmFrame);
        count -= bytes / sizeof(TdmFrame);
    }
}

#ifdef PHOTOPAINTER_AUDIO_DIAGNOSTICS
// USB-only acoustic loopback. Compare each ADC with the local speaker off
// and on, then attenuate one input at a time to verify slot independence.
void testSpeaker() {
    constexpr int n = 480;
    int16_t output[n];
    float sine[n], cosine[n];
    const int first = readReg(0x40, 0x43), second = readReg(0x40, 0x44);
    Serial.printf("Loopback mode=%02x PGA=%02x/%02x I2S=%02x/%02x\n", readReg(0x40, 8), first, second,
                  readReg(0x40, 0x11), readReg(0x40, 0x12));
    if (first < 0 || second < 0) return;
    auto measureTone = [&](int hz, int amplitude, int attenuated) {
        for (int i = 0; i < n; ++i) {
            float phase = 2.f * PI * float(i * hz) / 24000.f;
            sine[i] = sinf(phase);
            cosine[i] = cosf(phase);
            output[i] = int16_t(amplitude * sine[i]);
        }
        float power[3]{}, residual[3]{};
        int clips[3]{}, zeros[3]{};
        int blocks = 0;
        for (int b = 0; b < 23; ++b) {
            speakMono(output, n);
            if (readAudio(n) != n || b < 12) continue;
            ++blocks;
            for (int c = 0; c < 3; ++c) {
                float s = 0, q = 0, sum = 0, energy = 0;
                for (int i = 0; i < n; ++i) {
                    const float x = c == 2 ? rx[i].reference() : rx[i].mic(c);
                    s += x * sine[i];
                    q += x * cosine[i];
                    sum += x;
                    energy += x * x;
                    if (!x) ++zeros[c];
                    if (fabsf(x) >= 32760) ++clips[c];
                }
                const float tone = 2 * (s * s + q * q) / (n * n);
                power[c] += tone;
                residual[c] += std::max(0.f, energy / n - (sum / n) * (sum / n) - tone);
            }
        }
        auto db = [&](float p) {
            return 10.f * log10f(std::max(0.001f, p) / (std::max(1, blocks) * 1073741824.f));
        };
        Serial.printf(
            "Loopback Hz=%d drive=%d atten=%d blocks=%d tone=%.1f/%.1f/%.1f residual=%.1f/%.1f/%.1f "
            "clips=%d/%d/%d zero=%d/%d/%d of %d\n",
            hz, amplitude, attenuated, blocks, db(power[0]), db(power[1]), db(power[2]), db(residual[0]),
            db(residual[1]), db(residual[2]), clips[0], clips[1], clips[2], zeros[0], zeros[1], zeros[2],
            blocks * n);
    };
    measureTone(1000, 0, 0);
    for (int hz : {350, 1000, 2000, 3500, 5000})
        measureTone(hz, 800, 0);
    for (int c = 0; c < 2; ++c) {
        if (writeReg(0x40, 0x43 + c, 0x10)) measureTone(1000, 800, c + 1);
        writeReg(0x40, 0x43 + c, c ? second : first);
    }
    // With the external amplifier muted only the electrical reference should remain.
    digitalWrite(amplifier, LOW);
    measureTone(1000, 800, 3);
    digitalWrite(amplifier, HIGH);
    Serial.printf("Loopback end PGA=%02x/%02x\n", readReg(0x40, 0x43), readReg(0x40, 0x44));
}

// Local duplex test. A modulated harmonic signal exercises more than one
// frequency bin. No audio leaves RAM. Report raw and processed block energy.
void testDuplex() {
    int16_t drive[480], mono[480];
    resetMicStats();
    Serial.printf("DSP start heap=%u stack=%u\n", ESP.getFreeHeap(), uxTaskGetStackHighWaterMark(nullptr));
    // Same stimulus with the reference removed, then with it restored.
    for (int section = 0; section < 4; ++section) {
        float phase = 0;
        float energy[4]{};
        int peak[4]{};
        unsigned slow = 0, longest = 0;
        const uint32_t start = millis();
        for (int b = 0; b < 80; ++b) {
            for (int i = 0; i < 480; ++i) {
                float t = (b * 480 + i) / 24000.f;
                phase += 2.f * PI * (165 + 30 * sinf(2 * PI * 2 * t)) / 24000;
                if (phase > 2 * PI) phase -= 2 * PI;
                drive[i] = section == 0
                               ? 0
                               : int16_t((200 + 160 * sinf(2 * PI * 4 * t)) *
                                         (sinf(phase * 3) + sinf(phase * 7) + 0.6f * sinf(phase * 12)));
            }
            const uint32_t before = micros();
            if (readVoiceBlock(mono, section != 1) != 480) {
                Serial.println("DSP short read");
                return;
            }
            speakMono(drive, 480);
            const unsigned us = micros() - before;
            longest = std::max(longest, us);
            if (us > 30000) ++slow;
            if (b < 20) continue;
            for (int i = 0; i < 480; ++i) {
                const int values[] = {rx[i].mic(0), rx[i].mic(1), rx[i].reference(), mono[i]};
                for (int c = 0; c < 4; ++c) {
                    energy[c] += float(values[c]) * values[c];
                    peak[c] = std::max(peak[c], abs(values[c]));
                }
            }
        }
        auto db = [&](int c) {
            return 10.f * log10f(std::max(1.f, energy[c]) / (60.f * 480 * 1073741824.f));
        };
        Serial.printf("DSP section=%d active=%d ms=%u slow=%u maxUs=%u dB=%.1f/%.1f/%.1f/%.1f "
                      "peak=%d/%d/%d/%d stack=%u\n",
                      section, voiceDspActive(), millis() - start, slow, longest, db(0), db(1), db(2), db(3),
                      peak[0], peak[1], peak[2], peak[3], uxTaskGetStackHighWaterMark(nullptr));
    }
}

#endif

void playCue() {
    int16_t chime[480];
    for (int part = 0; part < 4; ++part) {
        for (int i = 0; i < 480; ++i) {
            const float t = float(part * 480 + i) / 24000;
            chime[i] = 2200 * sinf(PI * t / 0.08f) * sinf(2 * PI * 880 * t);
        }
        speakMono(chime, 480);
    }
}

// Physical long press only. Let the codec settle and drain the cue from RX.
bool testMicrophones() {
    if (!audioBegin()) return false;
    int16_t block[480];
    resetMicStats();
    for (int i = 0; i < 20; ++i)
        recordMono(block);
    playCue();
    for (int i = 0; i < 14; ++i)
        recordMono(block);
    setLights(indicators::Mode::Green);
    resetMicStats();
    startMicMeter();
    for (int i = 0; i < 300; ++i)
        if (!recordMono(block)) break;
    finishMicMeter();
    setLights(indicators::Mode::Off);
    playCue();
    delay(180);
    audioEnd();
    return micReport.blocks == 300;
}
