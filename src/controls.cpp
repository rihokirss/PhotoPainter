#include "frame.h"

void Frame::buttons() {
    static uint32_t keyDown, bootDown, click;
    const auto now = millis();
    if (!digitalRead(keyPin)) {
        if (!keyDown) keyDown = now;
        lastActivity = now;
    } else if (keyDown) {
        const auto duration = now - keyDown;
        keyDown = 0;
        if (duration >= 1800) {
            if (!busy.exchange(true)) {
                setState("Mikrofonitest · räägi pärast piiksu");
                if (!testMicrophones())
                    finish("Mikrofonitesti viga");
                else {
                    char result[96];
                    snprintf(result, sizeof(result), "Mikrofonid %d ja %d dBFS · väljund %d dBFS",
                             micReport.loud[0], micReport.loud[1], micReport.loud[2]);
                    lastActivity = millis();
                    busy = false;
                    setState(result);
                }
            }
        } else if (duration >= 700) {
            if (!busy) setState("Valmis");
        } else if (duration >= 35) {
            voice();
            // A held stop press must not start another session on release.
            wakeHeld = !digitalRead(keyPin);
        }
    }
    if (!digitalRead(bootPin)) {
        if (!bootDown) bootDown = now;
        lastActivity = now;
    } else if (bootDown) {
        const auto duration = now - bootDown;
        bootDown = 0;
        if (duration >= 5000) {
            click = 0;
            if (!busy.exchange(true)) setupWifi();
        } else if (duration >= 1000) {
            click = 0;
            if (!busy.exchange(true)) showJob({Action::Climate});
        } else if (duration >= 35) {
            if (click && now - click <= 420) {
                click = 0;
                if (!busy.exchange(true)) showJob({Action::Show, gallery.step(-1)});
            } else
                click = now;
        }
    }
    if (click && !bootDown && now - click > 420) {
        click = 0;
        if (!busy.exchange(true)) showJob({Action::Show, gallery.step(1)});
    }
}
