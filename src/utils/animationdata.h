#pragma once

#include "camera/camerapose.h"

#include <glm/glm.hpp>

#include <map>
#include <string>
#include <vector>

struct CameraClip {
    std::vector<CameraKey> keys;
};

struct LightingKey {
    float time = 0.0f;
    std::string state;
};

struct LightingClip {
    std::vector<LightingKey> keys;
};

struct TransformKey {
    float time = 0.0f;
    glm::vec3 translate = glm::vec3(0.0f);
    glm::vec3 rotate = glm::vec3(0.0f);
    glm::vec3 scale = glm::vec3(1.0f);
};

struct TransformTrack {
    bool isSmooth = false;
    std::string pivot;
    std::vector<TransformKey> keys;
};

struct TransformClip {
    std::map<std::string, TransformTrack> tracks;
};

struct AnimationData {
    std::map<std::string, CameraClip> camera;
    std::map<std::string, LightingClip> lighting;
    std::map<std::string, TransformClip> transforms;
};
