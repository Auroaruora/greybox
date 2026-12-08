#include "scene.h"

#include "debug/debug.h"
#include "gl/meshcache.h"
#include "gl/texturecache.h"

#include <algorithm>
#include <sstream>

static const SceneColor NoEmission = SceneColor(0.0f, 0.0f, 0.0f, 1.0f);

static const SceneLightData *findLight(const std::vector<SceneLightData> &lights, const std::string &name) {
    auto found = std::find_if(lights.begin(), lights.end(), [&name](const SceneLightData &light) {
        return light.name == name;
    });
    return found == lights.end() ? nullptr : &*found;
}

static const SceneColor &getEmission(const LightingState &lighting, const std::string &name) {
    auto found = lighting.emissive.find(name);
    return found == lighting.emissive.end() ? NoEmission : found->second;
}

static glm::vec4 blendDirection(const glm::vec4 &from, const glm::vec4 &to, float t) {
    glm::vec3 direction = glm::mix(glm::vec3(from), glm::vec3(to), t);
    float length = glm::length(direction);
    if (length < 0.0001f) {
        return t < 0.5f ? from : to;
    }
    return glm::vec4(direction / length, 0.0f);
}

static SceneLightData blendLight(const SceneLightData &from, const SceneLightData *to, float t) {
    SceneLightData light = from;
    if (to == nullptr) {
        light.color = from.color * (1.0f - t);
        return light;
    }
    light.color = glm::mix(from.color, to->color, t);
    light.pos = glm::mix(from.pos, to->pos, t);
    if (light.type != LightType::LIGHT_POINT) {
        light.dir = blendDirection(from.dir, to->dir, t);
    }
    return light;
}

static std::optional<glm::vec3> blendShade(const std::optional<glm::vec3> &from, const std::optional<glm::vec3> &to, float t) {
    if (from && to) {
        return glm::mix(*from, *to, t);
    }
    return t < 0.5f ? from : to;
}

static std::optional<SkyColors> blendSky(const std::optional<SkyColors> &from, const std::optional<SkyColors> &to, float t) {
    if (from && to) {
        return SkyColors{glm::mix(from->zenith, to->zenith, t), glm::mix(from->horizon, to->horizon, t)};
    }
    return t < 0.5f ? from : to;
}

bool Scene::load(const std::string &filepath, MeshCache &meshCache) {
    auto getMaterial = [&meshCache](const std::string &meshfile) { return meshCache.getMaterialName(meshfile); };
    RenderData parsed;
    std::vector<LightingState> lightingStates;
    std::vector<Viewpoint> viewpoints;
    std::map<std::string, glm::mat4> objectTransforms;
    if (!SceneParser::parse(filepath, getMaterial, parsed, lightingStates, viewpoints, objectTransforms)) {
        LOG_ERROR("failed to load " << filepath);
        return false;
    }

    m_data = std::move(parsed);
    m_filepath = filepath;
    m_lightingStates = std::move(lightingStates);
    m_viewpoints = std::move(viewpoints);
    m_objectTransforms = std::move(objectTransforms);
    m_lightingName.clear();
    m_emissiveShapes.clear();
    for (int i = 0; i < static_cast<int>(m_data.shapes.size()); i++) {
        const std::string &name = m_data.shapes[i].primitive.name;
        bool isEmissive = std::any_of(m_lightingStates.begin(), m_lightingStates.end(), [&name](const LightingState &lighting) {
            return lighting.emissive.contains(name);
        });
        if (isEmissive) {
            m_emissiveShapes.push_back(i);
        }
    }
    if (!m_lightingStates.empty()) {
        setLighting(m_lightingStates[0].name);
    }
    LOG_DEBUG(getSummary());
    return true;
}

void Scene::loadMeshes(MeshCache &meshCache) {
    for (RenderShapeData &shape : m_data.shapes) {
        if (shape.primitive.type == PrimitiveType::PRIMITIVE_MESH) {
            shape.mesh = &meshCache.getMesh(shape.primitive.meshfile);
            shape.bounds = &meshCache.getAABB(shape.primitive.meshfile);
        }
    }
}

void Scene::loadTextures(TextureCache &textureCache) {
    for (RenderShapeData &shape : m_data.shapes) {
        const SceneFileMap &map = shape.primitive.material.textureMap;
        shape.textureMap = map.isUsed ? textureCache.getTexture(map.filename) : nullptr;
        const SceneFileMap &bump = shape.primitive.material.bumpMap;
        shape.normalMap = bump.isUsed ? textureCache.getTexture(bump.filename, TextureFormat::Rgba8) : nullptr;
    }
}

std::string Scene::getSummary() const {
    int directional = 0, point = 0, spot = 0;
    for (const SceneLightData &light : m_data.lights) {
        switch (light.type) {
        case LightType::LIGHT_DIRECTIONAL: directional++; break;
        case LightType::LIGHT_POINT:       point++;       break;
        case LightType::LIGHT_SPOT:        spot++;        break;
        }
    }

    const glm::vec4 &pos  = m_data.cameraData.pos;
    const glm::vec4 &look = m_data.cameraData.look;

    std::ostringstream out;
    out << "loaded " << m_filepath << "\n"
        << "  shapes: " << m_data.shapes.size() << "\n"
        << "  lights: " << m_data.lights.size()
        << " (directional " << directional
        << ", point " << point
        << ", spot " << spot << ")\n"
        << "  camera: pos (" << pos.x << ", " << pos.y << ", " << pos.z << ")"
        << "  look (" << look.x << ", " << look.y << ", " << look.z << ")";
    return out.str();
}

void Scene::setLightEnabled(int index, bool enabled) {
    SceneLightData &light = m_data.lights[index];
    light.enabled = enabled;
    if (light.emitter.empty()) {
        return;
    }

    for (RenderShapeData &shape : m_data.shapes) {
        if (shape.primitive.name == light.emitter) {
            shape.emissiveEnabled = enabled;
        }
    }
}

int Scene::getLightIndex(const std::string &name) const {
    for (int i = 0; i < static_cast<int>(m_data.lights.size()); i++) {
        if (m_data.lights[i].name == name) {
            return i;
        }
    }
    return -1;
}

void Scene::setShapeTransform(int index, const glm::mat4 &ctm) {
    RenderShapeData &shape = m_data.shapes[index];
    shape.ctm = ctm;
    shape.inverseCtm = glm::inverse(ctm);
    shape.normalMatrix = glm::transpose(glm::mat3(shape.inverseCtm));
}

void Scene::setShapeVisible(int index, bool visible) {
    m_data.shapes[index].visible = visible;
}

void Scene::setShapeEmissiveMap(int index, const Texture2D *texture) {
    m_data.shapes[index].emissiveMap = texture;
}

const LightingState *Scene::findLighting(const std::string &name) const {
    auto found = std::find_if(m_lightingStates.begin(), m_lightingStates.end(), [&name](const LightingState &lighting) {
        return lighting.name == name;
    });
    if (found == m_lightingStates.end()) {
        LOG_INFO("scene: no lighting named " << name);
        return nullptr;
    }
    return &*found;
}

void Scene::setLighting(const std::string &name) {
    const LightingState *found = findLighting(name);
    if (found == nullptr) {
        return;
    }
    const LightingState &lighting = *found;
    m_lightingName = lighting.name;
    m_data.lights = lighting.lights;
    m_data.globalData.ambientLight = lighting.ambient;
    m_data.sky = lighting.sky;
    m_data.toonShade = lighting.toonShade;

    for (RenderShapeData &shape : m_data.shapes) {
        shape.emissiveEnabled = true;
        SceneMaterial &material = shape.primitive.material;

        material.cEmissive = getEmission(lighting, shape.primitive.name);
    }
}

void Scene::blendLighting(const std::string &from, const std::string &to, float t) {
    const LightingState *a = findLighting(from);
    const LightingState *b = findLighting(to);
    if (a == nullptr || b == nullptr) {
        return;
    }
    m_lightingName = t < 0.5f ? a->name : b->name;
    m_data.globalData.ambientLight = glm::mix(a->ambient, b->ambient, t);
    m_data.sky = blendSky(a->sky, b->sky, t);
    m_data.toonShade = blendShade(a->toonShade, b->toonShade, t);

    std::vector<SceneLightData> lights;
    for (const SceneLightData &light : a->lights) {
        const SceneLightData *other = findLight(b->lights, light.name);
        if (other != nullptr || t < 1.0f) {
            lights.push_back(blendLight(light, other, t));
        }
    }
    for (const SceneLightData &light : b->lights) {
        if (findLight(a->lights, light.name) == nullptr && t > 0.0f) {
            lights.push_back(blendLight(light, nullptr, 1.0f - t));
        }
    }
    for (SceneLightData &light : lights) {
        const SceneLightData *current = findLight(m_data.lights, light.name);
        light.enabled = current == nullptr || current->enabled;
    }
    m_data.lights = std::move(lights);

    for (int index : m_emissiveShapes) {
        SceneMaterial &material = m_data.shapes[index].primitive.material;
        const std::string &name = m_data.shapes[index].primitive.name;
        material.cEmissive = glm::mix(getEmission(*a, name), getEmission(*b, name), t);
    }
}

const std::string &Scene::getFilepath() const {
    return m_filepath;
}

const RenderData &Scene::getRenderData() const {
    return m_data;
}

const SceneCameraData &Scene::getCameraData() const {
    return m_data.cameraData;
}

const std::vector<SceneLightData> &Scene::getLights() const {
    return m_data.lights;
}

const std::vector<RenderShapeData> &Scene::getShapes() const {
    return m_data.shapes;
}

const std::vector<LightingState> &Scene::getLightingStates() const {
    return m_lightingStates;
}

const std::string &Scene::getLightingName() const {
    return m_lightingName;
}

const std::vector<Viewpoint> &Scene::getViewpoints() const {
    return m_viewpoints;
}

const glm::mat4 *Scene::getObjectTransform(const std::string &name) const {
    auto found = m_objectTransforms.find(name);
    return found == m_objectTransforms.end() ? nullptr : &found->second;
}
