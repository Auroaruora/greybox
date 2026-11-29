#pragma once

#include "utils/animationdata.h"

#include <glm/glm.hpp>

#include <map>
#include <string>
#include <vector>

class MeshCache;
class Scene;

struct TransformTarget {
    std::vector<int> shapes;
    std::vector<glm::mat4> bases;
    glm::mat3 frame = glm::mat3(1.0f);
    glm::vec3 pivot = glm::vec3(0.0f);
    TransformTrack track;
    float time = 0.0f;
    bool isPlaying = false;
};

class Animator {
public:
    void load(const Scene &scene, MeshCache &meshCache, const AnimationData &animations);
    void playLighting(const std::string &clip);
    void playTransform(const std::string &clip);
    void update(float deltaTime, Scene &scene);

private:
    std::map<std::string, LightingClip> m_lightingClips;
    std::map<std::string, std::vector<TransformTarget>> m_transformClips;
    const LightingClip *m_lighting = nullptr;
    float m_lightingTime = 0.0f;
};
