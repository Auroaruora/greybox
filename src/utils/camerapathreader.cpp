#include "camerapathreader.h"

#include "debug/debug.h"
#include "utils/paths.h"

#include <nlohmann/json.hpp>

#include <fstream>

using json = nlohmann::ordered_json;

static glm::vec3 readVec3(const json &value) {
    return glm::vec3(value.at(0).get<float>(), value.at(1).get<float>(), value.at(2).get<float>());
}

bool CameraPathReader::load(const std::string &file, std::vector<CameraKey> &keys) {
    try {
        std::ifstream stream(Paths::getAssetPath(file));
        json data = json::parse(stream);
        for (const json &entry : data) {
            CameraKey key;
            key.time = entry.at("time").get<float>();
            key.pose.position = readVec3(entry.at("position"));
            key.pose.look = readVec3(entry.at("look"));
            key.pose.up = readVec3(entry.at("up"));
            key.pose.heightAngle = glm::radians(entry.at("heightAngle").get<float>());
            keys.push_back(key);
        }
    } catch (const std::exception &error) {
        LOG_ERROR(file << ": " << error.what());
        return false;
    }
    return true;
}
