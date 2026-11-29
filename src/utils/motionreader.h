#pragma once

#include <glm/glm.hpp>

#include <string>
#include <vector>

struct MotionSource {
    std::string object;
    std::string part;
    std::string pivot;
    glm::vec3 spin = glm::vec3(0.0f);
    glm::vec3 sway = glm::vec3(0.0f);
    float period = 1.0f;
};

namespace MotionReader {
bool loadMotions(const std::string &file, std::vector<MotionSource> &motions);
}
