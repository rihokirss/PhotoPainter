#include "photo_prompts.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <string>

int main() {
    const std::string scene = "Udune rabajärv päikesetõusul";
    const std::string requested = "Lähivõte kuldsest retriiverist";
    const std::string hints = R"([{"title":"Kuldne retriiver","tags":"koer, rand","current":true}])";
    for (bool wide : {false, true}) {
        const auto prompt = photoPrompts::image(scene, wide);
        assert(prompt.find(wide ? "Landscape 5:3" : "Portrait 3:5") == 0);
        assert(prompt.substr(prompt.size() - scene.size()) == scene);
        for (auto word : {"head", "feet", "tail", "dog", "retriever", "retriiver", "koer"})
            assert(prompt.find(word) == std::string::npos);
        assert(photoPrompts::image(requested, wide).find(requested) != std::string::npos);

        std::ifstream input("assets/session.json");
        DynamicJsonDocument session(12288);
        assert(!deserializeJson(session, input));
        auto live = session["session"].as<JsonObject>();
        const auto backend = live["delegation"]["responses"].as<JsonObject>();
        const auto rules = backend["instructions"].as<std::string>();
        photoPrompts::orient<std::string>(live, wide);
        assert(!session.overflowed());
        const auto orientation = wide ? " Raam on rõhtasendis (5:3)." : " Raam on püstasendis (3:5).";
        assert(backend["instructions"].as<std::string>() == rules + orientation);
        assert(live["instructions"].as<std::string>().find(orientation) != std::string::npos);
        unsigned lookup = 0, show = 0, generate = 0;
        for (JsonObject tool : backend["tools"].as<JsonArray>()) {
            if (tool["name"] == "gallery_hints") {
                assert(tool["strict"] == true && tool["parameters"]["properties"].size() == 0);
                ++lookup;
            }
            if (tool["name"] == "show_photo") ++show;
            if (tool["name"] == "generate_photo") ++generate;
        }
        assert(lookup == 1 && show == 1 && generate == 1);
    }

    // Exercise the same borrowed strings and escaping as the Live worker.
    for (const auto &data : {hints, std::string("[]"), std::string(2400, '"'),
                             std::string("Kas tõstan foto „Näidis“ prügikasti?")}) {
        std::string reply;
        assert(!photoPrompts::toolOutput(reply, "", data.c_str()));
        assert(photoPrompts::toolOutput(reply, "test-call", data.c_str()));
        assert(!photoPrompts::toolOutput(reply, "second-call", data.c_str()));
        DynamicJsonDocument parsed(4096);
        assert(!deserializeJson(parsed, reply));
        assert(parsed["type"] == "response.item.create");
        assert(parsed["item"]["type"] == "function_call_output");
        assert(parsed["item"]["call_id"] == "test-call");
        assert(parsed["item"]["output"].as<std::string>() == data);
    }
    std::cout << "Neutral framing, explicit requests, Live instructions and gallery tool replies passed\n";
}
