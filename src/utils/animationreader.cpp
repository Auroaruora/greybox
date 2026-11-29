#include "animationreader.h"

#include "debug/debug.h"
#include "utils/paths.h"

#include <nlohmann/json.hpp>

#include <fstream>

using json = nlohmann::ordered_json;

static glm::vec3 readVec3(const json &value) {
    return glm::vec3(value.at(0).get<float>(), value.at(1).get<float>(), value.at(2).get<float>());
}

static CameraClip readCameraClip(const json &data) {
    CameraClip clip;
    for (const json &entry : data.at("keys")) {
        CameraKey key;
        key.time = entry.at("time").get<float>();
        key.pose.position = readVec3(entry.at("position"));
        key.pose.look = readVec3(entry.at("look"));
        key.pose.up = readVec3(entry.at("up"));
        key.pose.heightAngle = glm::radians(entry.at("heightAngle").get<float>());
        clip.keys.push_back(key);
    }
    return clip;
}

static LightingClip readLightingClip(const json &data) {
    LightingClip clip;
    for (const json &entry : data.at("keys")) {
        LightingKey key;
        key.time = entry.at("time").get<float>();
        key.state = entry.at("state").get<std::string>();
        clip.keys.push_back(key);
    }
    return clip;
}

static TransformTrack readTransformTrack(const json &data) {
    TransformTrack track;
    track.isSmooth = data.value("smooth", false);
    track.pivot = data.value("pivot", "center");
    for (const json &entry : data.at("keys")) {
        TransformKey key;
        key.time = entry.at("time").get<float>();
        if (entry.contains("translate")) {
            key.translate = readVec3(entry.at("translate"));
        }
        if (entry.contains("rotate")) {
            key.rotate = readVec3(entry.at("rotate"));
        }
        if (entry.contains("scale")) {
            key.scale = readVec3(entry.at("scale"));
        }
        track.keys.push_back(key);
    }
    return track;
}

static TransformClip readTransformClip(const json &data) {
    TransformClip clip;
    for (const auto &[target, track] : data.items()) {
        clip.tracks[target] = readTransformTrack(track);
    }
    return clip;
}

bool AnimationReader::load(const std::string &file, AnimationData &animations) {
    try {
        std::ifstream stream(Paths::getAssetPath(file));
        json data = json::parse(stream);
        if (data.contains("camera")) {
            for (const auto &[name, clip] : data.at("camera").items()) {
                animations.camera[name] = readCameraClip(clip);
            }
        }
        if (data.contains("lighting")) {
            for (const auto &[name, clip] : data.at("lighting").items()) {
                animations.lighting[name] = readLightingClip(clip);
            }
        }
        if (data.contains("transforms")) {
            for (const auto &[name, clip] : data.at("transforms").items()) {
                animations.transforms[name] = readTransformClip(clip);
            }
        }
    } catch (const std::exception &error) {
        LOG_ERROR(file << ": " << error.what());
        return false;
    }
    return true;
}
