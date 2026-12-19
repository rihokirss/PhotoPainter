#include "frame.h"
#include "key_transport.h"
#include "portal.h"
#include "ai.h"
#include "vision.h"
#include "trash.h"

namespace {
TimerHandle_t startBlink(bool quiet) {
    if (quiet) return nullptr;
    auto timer = xTimerCreate("green", pdMS_TO_TICKS(380), pdTRUE, nullptr,
                              [](TimerHandle_t) { digitalWrite(greenPin, !digitalRead(greenPin)); });
    if (timer) xTimerStart(timer, portMAX_DELAY);
    return timer;
}

void stopBlink(TimerHandle_t timer) {
    if (timer) xTimerDelete(timer, portMAX_DELAY);
    digitalWrite(greenPin, HIGH);
}
} // namespace

const char *Frame::describeMissing(uint32_t id, bool cropOnly) {
    if (!gallery.exists(id)) return "Fotot ei leitud";
    auto old = gallery.details(id);
    if (cropOnly ? old.crop.ai : !old.empty()) return nullptr;
    if (!WiFi.isConnected() || !clockReady() || apiKey.isEmpty())
        return "Kirjeldamiseks puudub ühendus või API võti";
    const uint8_t *jpeg;
    size_t size;
    if (!gallery.read(id, jpeg, size)) return "Fotot ei saanud lugeda";
    setState(cropOnly ? "Valin foto kadreeringut" : "Kirjeldan fotot");
    WiFi.setSleep(false);
    PhotoDetails details;
    const auto error = describePhoto(apiKey, jpeg, size, details);
    WiFi.setSleep(true);
    gallery.release(jpeg);
    if (error) return error;
    if (cropOnly) {
        old.crop = details.crop;
        details = old;
    }
    if (!gallery.describe(id, details)) return "Kirjeldust ei saanud salvestada";
    return nullptr;
}

void Frame::showJob(Job job) {
    if (job.action == Action::SetKey || job.action == Action::CheckKey || job.action == Action::RemoveKey)
        return changeKey(job);
    if (job.action == Action::LightMode) {
        if (!prefs.putBool("quietLights", job.id != 0))
            return finish("Märgutulede seadet ei saanud salvestada");
        quietLights = job.id != 0;
        return finish();
    }
    if (job.action == Action::TestLights) {
        setState("Märgutulede test · roheline");
        digitalWrite(greenPin, LOW);
        delay(2000);
        digitalWrite(greenPin, HIGH);
        setState("Märgutulede test · punane");
        digitalWrite(redPin, LOW);
        delay(2000);
        digitalWrite(redPin, HIGH);
        return finish();
    }
    if (job.action == Action::CheckRelease) {
        auto timer = startBlink(quietLights);
        checkRelease();
        stopBlink(timer);
        return;
    }
    if (job.action == Action::LocalName) {
        const String next(reinterpret_cast<const char *>(job.payload));
        freeJobPayload(job);
        if (!next.length() || !prefs.putString("localName", next))
            return finish("Nime salvestamine ebaõnnestus");
        localName = next;
        return finish(advertise() ? nullptr : "Nimi salvestatud, mDNS ei käivitunud");
    }
    if (job.action == Action::ScanWifi) {
        scanWifi();
        return finish();
    }
    if (job.action == Action::Wifi || job.action == Action::ForgetWifi || job.action == Action::JoinSaved)
        return changeWifi(job);
    if (job.action == Action::TrashCurrent) {
        if (!trash::validTime(time(nullptr)) || job.id != gallery.selected() || !gallery.canReplace())
            return finish("Fotot ei saa praegu prügikasti tõsta");
        const auto previous = gallery.step(-1);
        setState("Ekraan uueneb");
        if (!previous || previous == job.id || !gallery.show(previous))
            return finish("Eelmist fotot ei saanud kuvada. Foto jäi alles.");
        scheduleStart = millis();
        if (!gallery.remove(job.id)) return finish("Pilt vahetus, kuid foto jäi galeriisse.");
        return finish();
    }
    if (job.action == Action::AutoDescribe) {
        if (!prefs.putBool("autoDescribe", job.id != 0)) return finish("Seadet ei saanud salvestada");
        autoDescribe = job.id != 0;
        return finish();
    }
    if (job.action == Action::Describe || job.action == Action::Crop)
        return finish(describeMissing(job.id, job.action == Action::Crop));
    if (job.action == Action::Generate) {
        String prompt(reinterpret_cast<const char *>(job.payload));
        free(job.payload);
        if (prompt.length() != job.size) return finish("Mälu ei jätku");
        return createImage(prompt);
    }
    const auto room = gallery.climate();
    if (job.action == Action::RefocusRoom) {
        setState("Uuendan sisekliima pildiriba");
        return finish(gallery.refocusRoom(job.id) ? nullptr : "Fookus salvestati, kuid pildiriba ei uuenenud");
    }
    if (job.action == Action::Slides) {
        const auto plan = slideshow::Plan::decode(job.id);
        if (!prefs.putUInt("slidePlan", plan.encode())) return finish("Ajastust ei saanud salvestada");
        if (slides.daily != plan.daily) dailyDue = 0;
        if (!room.valid && (slides.minutes != plan.minutes || slides.favorites != plan.favorites))
            scheduleStart = millis();
        slides = plan;
        return finish();
    }
    if (job.action == Action::Orientation && gallery.isWide() == bool(job.id)) return finish();
    if (job.action == Action::RoomMode) {
        if (!prefs.putUChar("roomMode", job.id)) return finish("Seadet ei saanud salvestada");
        roomAuto = job.id == 1;
        if (room.valid) scheduleStart = millis();
        return finish();
    }
    if (job.action == Action::Surprise) {
        job.id = gallery.surprise();
        if (!job.id) return finish("Galeriis pole teist fotot");
        job.action = Action::Show;
    }
    if (job.action == Action::Show && !job.id) return finish();
    if (job.action == Action::Climate && room.valid && !gallery.selected())
        return finish("Lisa galeriisse foto");
    if ((job.action == Action::Climate && !room.valid) || job.action == Action::MeasureRoom) {
        readings = measure();
        if (!isfinite(readings.temperature) || !isfinite(readings.humidity))
            return finish("Andurit ei saanud lugeda");
    }
    setState("Ekraan uueneb");
    bool ok;
    if (job.action == Action::Upload) {
        uint32_t storedId = 0;
        ok = gallery.add(job.payload, job.size, storedId);
        free(job.payload);
        scheduleStart = millis();
        if (autoDescribe && !apiKey.isEmpty() && storedId) {
            if (const auto error = describeMissing(storedId)) {
                String note =
                    String(ok ? "Foto on raamil. " : "Foto salvestati, kuvamine ebaõnnestus. ") + error;
                return finish(note.c_str());
            }
        }
        if (storedId && !ok)
            return finish("Foto salvestati galeriisse, kuid ekraan ei kinnitanud värskendust");
    } else if (job.action == Action::DitherTest || job.action == Action::HybridTest) {
        ok = gallery.compareDithering(job.id, job.action == Action::HybridTest ? DitherMode::Hybrid
                                                                               : DitherMode::Classic);
    } else if (job.action == Action::Brightness) {
        ok = gallery.adjust(job.tone);
    } else if (job.action == Action::Orientation) {
        ok = gallery.orient(job.id != 0);
    } else if (job.action == Action::Climate || job.action == Action::MeasureRoom) {
        ok = room.valid && job.action == Action::Climate
                 ? gallery.show(gallery.selected())
                 : gallery.showClimate(sampleRoom(readings.temperature, readings.humidity));
    } else if (job.action == Action::Rotate) {
        ok = room.valid ? gallery.showClimate(room, true) : gallery.show(gallery.selected(), true);
    } else
        ok = gallery.show(job.id);
    scheduleStart = millis();
    finish(ok ? nullptr : "Foto laadimine või kuvamine ebaõnnestus");
}

const char *Frame::aiUnavailable() {
    if (!WiFi.isConnected()) return "Wi-Fi puudub";
    if (apiKey.isEmpty()) return "API võti puudub";
    if (!clockReady()) return "Ootan võrgukella";
    if (!gallery.writable()) return "Salvestusruum puudub";

    return nullptr;
}

void Frame::voice() {
    if (busy.exchange(true)) return;
    if (auto reason = aiUnavailable()) return finish(reason);
    const uint32_t released = keyButton.releasedAt();
    const uint32_t keyWait = millis() - released;
    if (roaming.needsVoiceCheck()) {
        setState("Kontrollin Wi-Fi signaali");
        const auto outcome = roaming.beforeVoice([] { return digitalRead(keyPin) == LOW; });
        if (outcome == Roaming::Check::Cancelled) return finish();
        if (outcome == Roaming::Check::Offline) return finish("Wi-Fi ühendus ei taastunud");
    }
    startedLive = millis();
    setState("Ühendan Live’iga");
    WiFi.setSleep(false);
    const uint32_t target = gallery.canReplace() ? gallery.selected() : 0;
    const auto &hints = gallery.voiceHints();
    Conversation session = talk(apiKey, hints.json, gallery.isWide(), target, hints.title, released,
                                [this](const char *message) {
                                    state = message;
                                    updateStatus();
                                });
    if (session.connectionFailed) roaming.connectionFailed();
    lastStart = session.startup;
    lastStart.keyWait = keyWait;
    lastStart.wifi = startedLive - released;
    startedLive = 0;
    lastSeconds = session.seconds;
    queueMs = session.queueMs;
    duplexMs = session.duplexMs;
    audioGaps = session.gaps;
    gapRxMs = session.gapRxMs;
    gapDspUs = session.gapDspUs;
    maxDspUs = session.maxDspUs;
    if (session.closed) prefs.putUInt("duration", lastSeconds);
    if (session.action != VoiceAction::Generate || session.error) WiFi.setSleep(true);
    if (session.error || !session.closed) return finish(session.error);
    if (session.trashId) return showJob({Action::TrashCurrent, session.trashId});
    if (session.action == VoiceAction::Favorite) {
        const auto id = gallery.selected();
        if (!id || gallery.climate().valid) return finish("Raamil ei ole praegu fotot");
        return finish(gallery.favorite(id, true) ? nullptr : "Lemmikut ei saanud salvestada");
    }
    if (session.action == VoiceAction::Surprise) return showJob({Action::Surprise});
    if (session.prompt.isEmpty()) return finish();
    if (session.action == VoiceAction::Show) {
        const uint32_t id = gallery.findPhoto(session.prompt);
        if (!id) return finish("Galeriis sobivat fotot ei leitud");
        return showJob({Action::Show, id});
    }
    if (session.action == VoiceAction::Generate) return createImage(session.prompt);
    finish();
}

void Frame::createImage(const String &prompt) {
    if (auto reason = aiUnavailable()) {
        WiFi.setSleep(true);
        return finish(reason);
    }
    if (!gallery.hasSpace(maxPhoto)) {
        WiFi.setSleep(true);
        return finish("Piltide jaoks pole piisavalt vaba ruumi");
    }
    WiFi.setSleep(false);
    auto jpeg = static_cast<uint8_t *>(ps_malloc(maxPhoto));
    if (!jpeg) {
        WiFi.setSleep(true);
        return finish("Päringut ei saanud alustada");
    }
    setState("Loon pilti");
    auto timer = startBlink(quietLights);
    int status = 0;
    size_t size = generate(apiKey, prompt, jpeg, status, gallery.isWide());
    stopBlink(timer);
    WiFi.setSleep(true);
    if (!size) {
        free(jpeg);
        if (status == 401) return finish("Kontrolli API võtit");
        if (status == 429) return finish("OpenAI kasutuslimiit");
        return finish("Pildi genereerimine ebaõnnestus");
    }
    showJob({Action::Upload, 0, jpeg, size});
}
