#pragma once

#include "utils/scenedata.h"

#include <glm/glm.hpp>

#include <vector>

struct ShadowViews {
    std::vector<glm::mat4> matrices;
    float nearPlane = 0.0f;
    float farPlane = 1.0f;
    float width = 0.0f;
};

// The views from which one light sees everything inside the sphere (center, radius).
// Directional: one box. Spot: one pyramid. Point: six pyramids, +x -x +y -y +z -z.
// width is the box's width, or a pyramid's width at distance 1.
ShadowViews makeShadowViews(const SceneLightData &light, const glm::vec3 &center, float radius);
