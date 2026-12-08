#include "shadowpass.h"

#include "gl/mesh.h"
#include "interaction/aabb.h"
#include "render/shadowviews.h"
#include "utils/shaderloader.h"

static const int PlaceholderResolution = 1;

void ShadowPass::initialize() {
    ShaderLoader::load(m_shader, "shaders/shadow.vert", "shaders/shadow.frag");
    m_uniforms.lightSpaceMatrix = m_shader.getLocation("lightSpaceMatrix");
    m_uniforms.modelMatrix = m_shader.getLocation("modelMatrix");
    m_map.create(PlaceholderResolution, 1);
}

void ShadowPass::render(const RenderData &data) {
    m_views.clear();
    m_lights.fill(ShadowLight());

    glm::vec3 center(0.0f);
    float radius = 0.0f;
    if (!m_settings.isEnabled || !m_shader.isValid() || !getBounds(data, center, radius)) {
        return;
    }
    if (m_map.getResolution() != m_settings.resolution || m_map.getLayers() != MaxViews) {
        m_map.create(m_settings.resolution, MaxViews);
    }

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    m_shader.bind();

    // The same order and the same limit as ShadingProgram::setLights.
    int count = 0;
    for (const SceneLightData &light : data.lights) {
        if (!light.enabled) {
            continue;
        }
        if (count == MaxLights) {
            break;
        }
        int index = count++;
        if (!light.castsShadow) {
            continue;
        }

        ShadowViews views = makeShadowViews(light, center, radius);
        int first = static_cast<int>(m_views.size());
        int viewCount = static_cast<int>(views.matrices.size());
        if (viewCount == 0 || first + viewCount > m_map.getLayers()) {
            continue;
        }

        glm::vec2 clip(views.nearPlane, views.farPlane);
        m_lights[index].firstView = first;
        m_lights[index].clip = clip;
        m_lights[index].texel = views.width / static_cast<float>(m_map.getResolution());

        for (const glm::mat4 &matrix : views.matrices) {
            m_map.bindLayer(static_cast<int>(m_views.size()));
            glClear(GL_DEPTH_BUFFER_BIT);
            m_shader.setMat4(m_uniforms.lightSpaceMatrix, matrix);
            drawShapes(data);
            m_views.push_back({matrix, clip, light.type == LightType::LIGHT_DIRECTIONAL});
        }
    }

    m_shader.unbind();
    m_map.unbind();
}

bool ShadowPass::getBounds(const RenderData &data, glm::vec3 &center, float &radius) const {
    AABB bounds;
    for (const RenderShapeData &shape : data.shapes) {
        if (shape.mesh == nullptr || !shape.visible || shape.bounds == nullptr || !shape.bounds->isValid()) {
            continue;
        }
        bounds.expand(*shape.bounds, shape.ctm);
    }
    if (!bounds.isValid()) {
        return false;
    }
    center = bounds.getCenter();
    radius = glm::length(bounds.getMax() - bounds.getMin()) * 0.5f;
    return radius > 0.0f;
}

void ShadowPass::drawShapes(const RenderData &data) const {
    for (const RenderShapeData &shape : data.shapes) {
        if (shape.mesh == nullptr || !shape.visible) {
            continue;
        }
        m_shader.setMat4(m_uniforms.modelMatrix, shape.ctm);
        shape.mesh->draw();
    }
}

void ShadowPass::cleanup() {
    m_map.cleanup();
    m_shader.cleanup();
}

const ShadowSettings &ShadowPass::getSettings() const {
    return m_settings;
}

void ShadowPass::setSettings(const ShadowSettings &settings) {
    m_settings = settings;
}

const ShadowMap &ShadowPass::getMap() const {
    return m_map;
}

const ShadowLight &ShadowPass::getLight(int index) const {
    return m_lights[index];
}

const std::vector<ShadowView> &ShadowPass::getViews() const {
    return m_views;
}
