#pragma once
#include <ArduinoJson.h>

namespace photoPrompts {
// Both web and voice orders use the same subject-neutral framing.
template <class Text> Text image(const Text &request, bool wide) {
    return Text(wide ? "Landscape 5:3" : "Portrait 3:5") +
           " for a six-color e-paper frame. Realistic photo unless requested otherwise. "
           "Follow the requested composition. Unless a close-up or crop is requested, keep the main "
           "subject fully in frame with space around it. Do not introduce unrelated subjects. "
           "Clear shapes, good contrast and vivid natural colors. No added text. Request: " +
           request;
}

// Gallery metadata is only available as tool output, never as session instructions.
template <class Text> void orient(JsonObject live, bool wide) {
    const char *orientation = wide ? " Raam on rõhtasendis (5:3)." : " Raam on püstasendis (3:5).";
    live["instructions"] = live["instructions"].as<Text>() + orientation;
    JsonObject backend = live["delegation"]["responses"];
    backend["instructions"] = backend["instructions"].as<Text>() + orientation;
}

template <class Text> bool toolOutput(Text &message, const char *callId, const char *output) {
    if (!callId || !*callId || !output || !*output || message.length()) return false;
    // The const strings are borrowed only until serialization completes.
    StaticJsonDocument<512> reply;
    reply["type"] = "response.item.create";
    auto item = reply.createNestedObject("item");
    item["type"] = "function_call_output";
    item["call_id"] = callId;
    item["output"] = output;
    if (reply.overflowed()) return false;
    const auto size = measureJson(reply);
    return serializeJson(reply, message) == size && message.length() == size;
}
} // namespace photoPrompts
