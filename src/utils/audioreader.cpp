#include "audioreader.h"

#include "debug/debug.h"
#include "utils/paths.h"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>

using json = nlohmann::ordered_json;

static glm::vec3 readVec3(const json &value) {
    return glm::vec3(value.at(0).get<float>(), value.at(1).get<float>(), value.at(2).get<float>());
}

static AudioEffectSource readEffect(const json &data) {
    AudioEffectSource effect;
    effect.file = data.at("file").get<std::string>();
    effect.volume = data.value("volume", 1.0f);
    return effect;
}

static AudioLoopSource readLoop(const json &data) {
    AudioLoopSource loop;
    loop.file = data.at("file").get<std::string>();
    loop.volume = data.value("volume", 1.0f);
    loop.attach = data.value("attach", "");
    if (data.contains("position")) {
        loop.position = readVec3(data.at("position"));
    }
    loop.minDistance = data.value("near", loop.minDistance);
    loop.maxDistance = data.value("far", loop.maxDistance);
    loop.state = data.value("state", "");
    return loop;
}

bool AudioReader::load(const std::string &file, AudioData &audio) {
    std::string path = Paths::getAssetPath(file);
    if (!std::filesystem::exists(path)) {
        return true;
    }
    try {
        std::ifstream stream(path);
        json data = json::parse(stream);
        if (data.contains("effects")) {
            for (const auto &[name, effect] : data.at("effects").items()) {
                audio.effects[name] = readEffect(effect);
            }
        }
        if (data.contains("loops")) {
            for (const auto &[name, loop] : data.at("loops").items()) {
                audio.loops[name] = readLoop(loop);
            }
        }
    } catch (const std::exception &error) {
        LOG_ERROR(file << ": " << error.what());
        return false;
    }
    return true;
}
