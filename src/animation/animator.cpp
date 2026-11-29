#include "animator.h"

#include "debug/debug.h"
#include "gl/meshcache.h"
#include "screen/scene.h"

#include <glm/gtx/transform.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

template <typename Key>
static size_t findSegment(const std::vector<Key> &keys, float time) {
    size_t index = 0;
    while (index + 2 < keys.size() && keys[index + 1].time <= time) {
        index++;
    }
    return index;
}

static glm::vec3 getPivot(const std::string &name, const glm::vec3 &min, const glm::vec3 &max) {
    glm::vec3 center = (min + max) * 0.5f;
    if (name == "base") {
        return glm::vec3(center.x, min.y, center.z);
    }
    if (name == "top") {
        return glm::vec3(center.x, max.y, center.z);
    }
    if (name == "origin") {
        return glm::vec3(0.0f);
    }
    return center;
}

static glm::mat4 getRotation(const glm::vec3 &degrees) {
    glm::mat4 rotation = glm::rotate(glm::radians(degrees.y), glm::vec3(0.0f, 1.0f, 0.0f));
    rotation = rotation * glm::rotate(glm::radians(degrees.x), glm::vec3(1.0f, 0.0f, 0.0f));
    return rotation * glm::rotate(glm::radians(degrees.z), glm::vec3(0.0f, 0.0f, 1.0f));
}

static TransformKey getKey(const TransformTrack &track, float time) {
    size_t index = findSegment(track.keys, time);
    const TransformKey &from = track.keys[index];
    const TransformKey &to = track.keys[index + 1];
    float u = glm::clamp((time - from.time) / (to.time - from.time), 0.0f, 1.0f);
    if (track.isSmooth) {
        u = u * u * (3.0f - 2.0f * u);
    }
    TransformKey key;
    key.translate = glm::mix(from.translate, to.translate, u);
    key.rotate = glm::mix(from.rotate, to.rotate, u);
    key.scale = glm::mix(from.scale, to.scale, u);
    return key;
}

static void applyTransform(Scene &scene, const TransformTarget &target) {
    TransformKey key = getKey(target.track, target.time);
    glm::mat4 local = glm::translate(key.translate) * getRotation(key.rotate) * glm::scale(key.scale);
    glm::mat4 frame(target.frame);
    glm::mat4 transform = glm::translate(target.pivot) * frame * local * glm::transpose(frame) * glm::translate(-target.pivot);
    for (size_t i = 0; i < target.shapes.size(); i++) {
        scene.setShapeTransform(target.shapes[i], transform * target.bases[i]);
    }
}

static void applyLighting(Scene &scene, const LightingClip &clip, float time) {
    const std::vector<LightingKey> &keys = clip.keys;
    size_t index = findSegment(keys, time);
    const LightingKey &from = keys[index];
    const LightingKey &to = keys[std::min(index + 1, keys.size() - 1)];
    float span = to.time - from.time;
    float t = span > 0.0f ? glm::clamp((time - from.time) / span, 0.0f, 1.0f) : 1.0f;
    scene.blendLighting(from.state, to.state, t);
}

static bool findTarget(const Scene &scene, MeshCache &meshCache, const std::string &name, const std::string &pivot,
                       TransformTarget &target) {
    size_t split = name.find('/');
    bool isPart = split != std::string::npos;
    std::string shapeName = isPart ? name.substr(0, split) + "_" + name.substr(split + 1) : name + "_";

    glm::vec3 min(std::numeric_limits<float>::max());
    glm::vec3 max(std::numeric_limits<float>::lowest());
    glm::mat4 holder(1.0f);
    const std::vector<RenderShapeData> &shapes = scene.getShapes();
    for (int i = 0; i < static_cast<int>(shapes.size()); i++) {
        const std::string &shape = shapes[i].primitive.name;
        if (isPart ? shape != shapeName : !shape.starts_with(shapeName)) {
            continue;
        }
        const AABB &aabb = meshCache.getAABB(shapes[i].primitive.meshfile);
        min = glm::min(min, aabb.getMin());
        max = glm::max(max, aabb.getMax());
        holder = shapes[i].ctm;
        target.shapes.push_back(i);
        target.bases.push_back(shapes[i].ctm);
    }
    target.frame = glm::mat3(glm::normalize(glm::vec3(holder[0])), glm::normalize(glm::vec3(holder[1])),
                             glm::normalize(glm::vec3(holder[2])));
    target.pivot = glm::vec3(holder * glm::vec4(getPivot(pivot, min, max), 1.0f));
    return !target.shapes.empty();
}

void Animator::load(const Scene &scene, MeshCache &meshCache, const AnimationData &animations) {
    m_lightingClips = animations.lighting;
    for (const auto &[name, clip] : animations.transforms) {
        std::vector<TransformTarget> &targets = m_transformClips[name];
        for (const auto &[targetName, track] : clip.tracks) {
            TransformTarget target;
            if (track.keys.size() < 2 || !findTarget(scene, meshCache, targetName, track.pivot, target)) {
                LOG_ERROR("animator: cannot animate " << targetName);
                continue;
            }
            target.track = track;
            targets.push_back(std::move(target));
        }
    }
}

void Animator::playLighting(const std::string &clip) {
    auto found = m_lightingClips.find(clip);
    if (found == m_lightingClips.end() || found->second.keys.empty()) {
        LOG_ERROR("animator: no lighting clip named " << clip);
        return;
    }
    m_lighting = &found->second;
    m_lightingTime = 0.0f;
}

void Animator::playTransform(const std::string &clip) {
    auto found = m_transformClips.find(clip);
    if (found == m_transformClips.end()) {
        LOG_ERROR("animator: no transform clip named " << clip);
        return;
    }
    for (TransformTarget &target : found->second) {
        target.time = 0.0f;
        target.isPlaying = true;
    }
}

void Animator::update(float deltaTime, Scene &scene) {
    if (m_lighting != nullptr) {
        float duration = m_lighting->keys.back().time;
        m_lightingTime = std::min(m_lightingTime + deltaTime, duration);
        applyLighting(scene, *m_lighting, m_lightingTime);
        if (m_lightingTime >= duration) {
            m_lighting = nullptr;
        }
    }
    for (auto &[name, targets] : m_transformClips) {
        for (TransformTarget &target : targets) {
            if (target.isPlaying) {
                target.time = std::fmod(target.time + deltaTime, target.track.keys.back().time);
                applyTransform(scene, target);
            }
        }
    }
}
