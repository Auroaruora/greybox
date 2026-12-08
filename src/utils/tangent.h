#pragma once

#include <glm/glm.hpp>

// The tangent of a surface point is the direction, on the surface, in which u grows.
// The bitangent is the direction in which v grows. With the normal they are the frame
// in which a normal map is written.
namespace Tangent {
// The tangent and the bitangent of one triangle. Returns false if there is none:
// the triangle has no area in space, or no area in uv.
bool ofTriangle(const glm::vec3 &p0, const glm::vec3 &p1, const glm::vec3 &p2,
                const glm::vec2 &uv0, const glm::vec2 &uv1, const glm::vec2 &uv2,
                glm::vec3 &tangent, glm::vec3 &bitangent);

// The tangent as one corner stores it. xyz: at a right angle to the corner's normal, length 1.
// w: +1 if the bitangent is cross(normal, tangent), -1 if the uv is mirrored.
glm::vec4 ofCorner(const glm::vec3 &normal, const glm::vec3 &tangent, const glm::vec3 &bitangent);
}
