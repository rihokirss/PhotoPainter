#include "frame.h"
#include "key_settings.h"
#include "key_transport.h"
#include "openai_http.h"

void Frame::changeKey(Job job) {
    const auto done = [this](const char *message, bool error = false) {
        keyResult = message;
        keyError = error;
        ++keyRevision;
        finish(error ? message : nullptr);
    };
    if (job.action == Action::RemoveKey) {
        if (prefs.isKey("token") && !prefs.remove("token"))
            return done("Võtme eemaldamine ebaõnnestus.", true);
        apiKey.clear();
        return done("Võti on raamist eemaldatud.");
    }
    const bool save = job.action == Action::SetKey;
    String candidate;
    if (save) {
        candidate = reinterpret_cast<const char *>(job.payload);
        freeJobPayload(job);
        if (candidate.length() != job.size) return done("Mälu ei jätku.", true);
    }
    const String &key = save ? candidate : apiKey;
    if (key.isEmpty()) return done("Raamis pole API-võtit.", true);
    if (!WiFi.isConnected() || !clockReady()) return done("Ootan Wi-Fi ühendust ja võrgukella.", true);
    setState("Kontrollin OpenAI võtit");
    const auto error = keySettings::checkError(checkOpenAIKey(key));
    if (error) return done(error, true);
    if (!save) return done("OpenAI võttis võtme vastu.");
    if (candidate != apiKey) {
        if (prefs.putString("token", candidate) != candidate.length())
            return done("Võtme salvestamine ebaõnnestus.", true);
        apiKey = std::move(candidate);
    }
    done("OpenAI võttis võtme vastu. Võti on salvestatud.");
}
