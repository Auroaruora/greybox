#include "objloader.h"

#include "debug/debug.h"
#include "gl/mesh.h"
#include "utils/paths.h"
#include "utils/tangent.h"

#include <glm/glm.hpp>

#include <array>
#include <cmath>
#include <fstream>
#include <map>
#include <sstream>

namespace {

struct VertexIndex {
    int position = -1;
    int uv = -1;
    int normal = -1;
};

struct ObjData {
    std::vector<glm::vec3> positions;
    std::vector<glm::vec2> uvs;
    std::vector<glm::vec3> normals;
};

int toIndex(const std::string &text, size_t count) {
    if (text.empty()) {
        return -1;
    }
    int index = std::stoi(text);
    return index > 0 ? index - 1 : static_cast<int>(count) + index;
}

bool inRange(int index, size_t count) {
    return index >= 0 && index < static_cast<int>(count);
}

VertexIndex parseVertexIndex(const std::string &token, const ObjData &obj) {
    std::istringstream stream(token);
    std::string position, uv, normal;
    std::getline(stream, position, '/');
    std::getline(stream, uv, '/');
    std::getline(stream, normal, '/');

    VertexIndex index;
    index.position = toIndex(position, obj.positions.size());
    index.uv = toIndex(uv, obj.uvs.size());
    index.normal = toIndex(normal, obj.normals.size());
    return index;
}

void appendVertex(std::vector<float> &vertexData, glm::vec3 position, glm::vec3 normal, glm::vec2 uv) {
    vertexData.insert(vertexData.end(), {position.x, position.y, position.z,
                                         normal.x, normal.y, normal.z,
                                         uv.x, uv.y,
                                         0.0f, 0.0f, 0.0f, 1.0f});
}

bool appendTriangle(std::vector<float> &vertexData, const ObjData &obj, const VertexIndex (&triangle)[3]) {
    for (const VertexIndex &index : triangle) {
        if (!inRange(index.position, obj.positions.size())) {
            return false;
        }
    }

    glm::vec3 a = obj.positions[triangle[0].position];
    glm::vec3 b = obj.positions[triangle[1].position];
    glm::vec3 c = obj.positions[triangle[2].position];
    glm::vec3 faceNormal = glm::cross(b - a, c - a);
    faceNormal = glm::length(faceNormal) > 0.0f ? glm::normalize(faceNormal) : glm::vec3(0.0f, 1.0f, 0.0f);

    for (const VertexIndex &index : triangle) {
        glm::vec3 position = obj.positions[index.position];
        glm::vec3 normal = inRange(index.normal, obj.normals.size()) ? obj.normals[index.normal] : faceNormal;
        glm::vec2 uv = inRange(index.uv, obj.uvs.size()) ? obj.uvs[index.uv] : glm::vec2(0.0f);
        appendVertex(vertexData, position, normal, uv);
    }
    return true;
}

const int Stride = Mesh::FloatsPerVertex;
const int NormalOffset = 3;
const int UvOffset = 6;
const int TangentOffset = 8;
const float KeyScale = 10000.0f;

using CornerKey = std::array<int, 6>;

struct TangentSum {
    glm::vec3 tangent = glm::vec3(0.0f);
    glm::vec3 bitangent = glm::vec3(0.0f);
};

glm::vec3 readVec3(const std::vector<float> &vertexData, size_t offset) {
    return glm::vec3(vertexData[offset], vertexData[offset + 1], vertexData[offset + 2]);
}

glm::vec2 readVec2(const std::vector<float> &vertexData, size_t offset) {
    return glm::vec2(vertexData[offset], vertexData[offset + 1]);
}

// Vertices with the same position and the same normal are one corner and share one tangent.
CornerKey getCornerKey(const std::vector<float> &vertexData, size_t vertex) {
    CornerKey key;
    for (int i = 0; i < 6; i++) {
        key[i] = static_cast<int>(std::lround(vertexData[vertex + i] * KeyScale));
    }
    return key;
}

// Tangents are worked out per triangle and added up per corner, so that a smooth surface
// has smooth tangents, as it has smooth normals.
void addTangents(std::vector<float> &vertexData) {
    std::map<CornerKey, TangentSum> sums;
    for (size_t triangle = 0; triangle + 3 * Stride <= vertexData.size(); triangle += 3 * Stride) {
        size_t a = triangle;
        size_t b = triangle + Stride;
        size_t c = triangle + 2 * Stride;

        glm::vec3 tangent, bitangent;
        if (!Tangent::ofTriangle(readVec3(vertexData, a), readVec3(vertexData, b), readVec3(vertexData, c),
                                 readVec2(vertexData, a + UvOffset), readVec2(vertexData, b + UvOffset), readVec2(vertexData, c + UvOffset),
                                 tangent, bitangent)) {
            continue;
        }
        tangent = glm::normalize(tangent);
        bitangent = glm::normalize(bitangent);
        for (size_t vertex : {a, b, c}) {
            TangentSum &sum = sums[getCornerKey(vertexData, vertex)];
            sum.tangent += tangent;
            sum.bitangent += bitangent;
        }
    }

    for (size_t vertex = 0; vertex + Stride <= vertexData.size(); vertex += Stride) {
        const TangentSum &sum = sums[getCornerKey(vertexData, vertex)];
        glm::vec4 tangent = Tangent::ofCorner(readVec3(vertexData, vertex + NormalOffset), sum.tangent, sum.bitangent);
        for (int i = 0; i < 4; i++) {
            vertexData[vertex + TangentOffset + i] = tangent[i];
        }
    }
}

}

bool ObjLoader::load(const std::string &filepath, std::vector<float> &vertexData, std::string &material) {
    std::ifstream file(Paths::getAssetPath(filepath));
    if (!file.is_open()) {
        LOG_ERROR("cannot open " << filepath);
        return false;
    }

    ObjData obj;
    vertexData.clear();
    material.clear();
    int skipped = 0;

    std::string line;
    while (std::getline(file, line)) {
        std::istringstream stream(line);
        std::string type;
        stream >> type;

        if (type == "usemtl" && material.empty()) {
            stream >> material;
        } else if (type == "v") {
            glm::vec3 position(0.0f);
            stream >> position.x >> position.y >> position.z;
            obj.positions.push_back(position);
        } else if (type == "vt") {
            glm::vec2 uv(0.0f);
            stream >> uv.x >> uv.y;
            obj.uvs.push_back(uv);
        } else if (type == "vn") {
            glm::vec3 normal(0.0f);
            stream >> normal.x >> normal.y >> normal.z;
            obj.normals.push_back(normal);
        } else if (type == "f") {
            std::vector<VertexIndex> face;
            std::string token;
            while (stream >> token && token[0] != '#') {
                face.push_back(parseVertexIndex(token, obj));
            }
            for (size_t i = 1; i + 1 < face.size(); i++) {
                if (!appendTriangle(vertexData, obj, {face[0], face[i], face[i + 1]})) {
                    skipped++;
                }
            }
        }
    }

    addTangents(vertexData);

    if (skipped > 0) {
        LOG_WARN(filepath << ": skipped " << skipped << " triangles with invalid indices");
    }
    LOG_DEBUG("loaded " << filepath << ": " << vertexData.size() / (3 * Stride) << " triangles");
    return true;
}