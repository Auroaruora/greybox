#pragma once

#include <glm/glm.hpp>

#include <map>
#include <optional>
#include <string>

struct AudioEffectSource {
    std::string file;
    float volume = 1.0f;
};

struct AudioLoopSource {
    std::string file;
    float volume = 1.0f;
    std::string attach;
    std::optional<glm::vec3> position;
    float minDistance = 1.0f;
    float maxDistance = 10.0f;
    std::string state;
};

struct AudioData {
    std::map<std::string, AudioEffectSource> effects;
    std::map<std::string, AudioLoopSource> loops;
};
