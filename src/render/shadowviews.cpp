#include "shadowviews.h"

#include <algorithm>
#include <cmath>

static const float SpotMargin = glm::radians(4.0f);
static const float SpotMaxFov = glm::radians(150.0f);
static const float PointFov = glm::radians(96.0f);
static const float PerspectiveNear = 0.1f;

static glm::mat4 viewMatrix(const glm::vec3 &eye, const glm::vec3 &look, const glm::vec3 &up) {
    glm::vec3 w = -glm::normalize(look);
    glm::vec3 v = glm::normalize(up - glm::dot(up, w) * w);
    glm::vec3 u = glm::cross(v, w);

    glm::mat4 rotation(1.0f);
    rotation[0][0] = u.x; rotation[1][0] = u.y; rotation[2][0] = u.z;
    rotation[0][1] = v.x; rotation[1][1] = v.y; rotation[2][1] = v.z;
    rotation[0][2] = w.x; rotation[1][2] = w.y; rotation[2][2] = w.z;

    glm::mat4 translation(1.0f);
    translation[3][0] = -eye.x;
    translation[3][1] = -eye.y;
    translation[3][2] = -eye.z;

    return rotation * translation;
}

static glm::mat4 boxMatrix(float halfSize, float nearPlane, float farPlane) {
    glm::mat4 box(1.0f);
    box[0][0] = 1.0f / halfSize;
    box[1][1] = 1.0f / halfSize;
    box[2][2] = -2.0f / (farPlane - nearPlane);
    box[3][2] = -(farPlane + nearPlane) / (farPlane - nearPlane);
    return box;
}

static glm::mat4 pyramidMatrix(float fov, float nearPlane, float farPlane) {
    float tanHalf = std::tan(fov / 2.0f);
    glm::mat4 pyramid(0.0f);
    pyramid[0][0] = 1.0f / tanHalf;
    pyramid[1][1] = 1.0f / tanHalf;
    pyramid[2][2] = -(farPlane + nearPlane) / (farPlane - nearPlane);
    pyramid[2][3] = -1.0f;
    pyramid[3][2] = -2.0f * farPlane * nearPlane / (farPlane - nearPlane);
    return pyramid;
}

// A light that points straight up or down has no up at (0, 1, 0).
static glm::vec3 upFor(const glm::vec3 &direction) {
    if (std::abs(direction.y) > 0.99f) {
        return glm::vec3(0.0f, 0.0f, 1.0f);
    }
    return glm::vec3(0.0f, 1.0f, 0.0f);
}

ShadowViews makeShadowViews(const SceneLightData &light, const glm::vec3 &center, float radius) {
    ShadowViews views;
    if (radius <= 0.0f) {
        return views;
    }

    if (light.type == LightType::LIGHT_DIRECTIONAL) {
        glm::vec3 direction = glm::normalize(glm::vec3(light.dir));
        glm::vec3 eye = center - direction * radius;
        views.nearPlane = 0.0f;
        views.farPlane = 2.0f * radius;
        views.width = 2.0f * radius;
        views.matrices.push_back(boxMatrix(radius, views.nearPlane, views.farPlane) * viewMatrix(eye, direction, upFor(direction)));
        return views;
    }

    glm::vec3 position = glm::vec3(light.pos);
    views.nearPlane = PerspectiveNear;
    views.farPlane = glm::length(position - center) + radius;

    if (light.type == LightType::LIGHT_SPOT) {
        glm::vec3 direction = glm::normalize(glm::vec3(light.dir));
        float fov = std::min(2.0f * light.angle + SpotMargin, SpotMaxFov);
        views.width = 2.0f * std::tan(fov / 2.0f);
        views.matrices.push_back(pyramidMatrix(fov, views.nearPlane, views.farPlane) * viewMatrix(position, direction, upFor(direction)));
        return views;
    }

    // The same order as shadowFace() in lighting.glsl.
    const glm::vec3 directions[6] = {
        glm::vec3(1.0f, 0.0f, 0.0f), glm::vec3(-1.0f, 0.0f, 0.0f),
        glm::vec3(0.0f, 1.0f, 0.0f), glm::vec3(0.0f, -1.0f, 0.0f),
        glm::vec3(0.0f, 0.0f, 1.0f), glm::vec3(0.0f, 0.0f, -1.0f),
    };
    views.width = 2.0f * std::tan(PointFov / 2.0f);
    glm::mat4 pyramid = pyramidMatrix(PointFov, views.nearPlane, views.farPlane);
    for (const glm::vec3 &direction : directions) {
        views.matrices.push_back(pyramid * viewMatrix(position, direction, upFor(direction)));
    }
    return views;
}
