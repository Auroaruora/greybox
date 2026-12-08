#include "tangent.h"

#include <cmath>

static const float NoUvArea = 1e-12f;
static const float NoArea = 1e-6f;
static const float NoLength = 1e-12f;

// Along an edge the position changes by edge and the uv by (du, dv):
//   edge1 = du1 * T + dv1 * B        edge2 = du2 * T + dv2 * B
// Solved for T and B, with f = 1 / (du1 * dv2 - du2 * dv1).
bool Tangent::ofTriangle(const glm::vec3 &p0, const glm::vec3 &p1, const glm::vec3 &p2,
                         const glm::vec2 &uv0, const glm::vec2 &uv1, const glm::vec2 &uv2,
                         glm::vec3 &tangent, glm::vec3 &bitangent) {
    glm::vec3 edge1 = p1 - p0;
    glm::vec3 edge2 = p2 - p0;
    glm::vec2 deltaUv1 = uv1 - uv0;
    glm::vec2 deltaUv2 = uv2 - uv0;

    float determinant = deltaUv1.x * deltaUv2.y - deltaUv2.x * deltaUv1.y;
    if (std::abs(determinant) < NoUvArea) {
        return false;
    }
    if (glm::length(glm::cross(edge1, edge2)) <= NoArea * glm::length(edge1) * glm::length(edge2)) {
        return false;
    }

    float f = 1.0f / determinant;
    tangent = f * (deltaUv2.y * edge1 - deltaUv1.y * edge2);
    bitangent = f * (-deltaUv2.x * edge1 + deltaUv1.x * edge2);
    return true;
}

glm::vec4 Tangent::ofCorner(const glm::vec3 &normal, const glm::vec3 &tangent, const glm::vec3 &bitangent) {
    glm::vec3 t = tangent - glm::dot(tangent, normal) * normal;
    if (glm::dot(t, t) < NoLength) {
        glm::vec3 axis = std::abs(normal.x) < 0.9f ? glm::vec3(1.0f, 0.0f, 0.0f) : glm::vec3(0.0f, 1.0f, 0.0f);
        return glm::vec4(glm::normalize(glm::cross(normal, axis)), 1.0f);
    }

    t = glm::normalize(t);
    float sign = glm::dot(glm::cross(normal, t), bitangent) < 0.0f ? -1.0f : 1.0f;
    return glm::vec4(t, sign);
}
