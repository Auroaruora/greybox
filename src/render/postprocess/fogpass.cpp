#include "fogpass.h"

static const std::string Name = "Fog";
static const std::string FragmentPath = "shaders/fog.frag";
static const int DepthUnit = 1;

FogPass::FogPass() : Pass(Name, FragmentPath) {
}

void FogPass::initialize() {
    Pass::initialize();
    m_uniforms.inverseViewProjection = shader.getLocation("inverseViewProjection");
    m_uniforms.cameraPos = shader.getLocation("cameraPos");
    m_uniforms.mode = shader.getLocation("mode");
    m_uniforms.color = shader.getLocation("color");
    m_uniforms.density = shader.getLocation("density");
    m_uniforms.start = shader.getLocation("start");
    m_uniforms.end = shader.getLocation("end");
    m_uniforms.falloff = shader.getLocation("falloff");
    m_uniforms.baseHeight = shader.getLocation("baseHeight");

    shader.bind();
    shader.setInt(shader.getLocation("sceneDepth"), DepthUnit);
    shader.unbind();
}

void FogPass::render(const Texture2D &source, const Framebuffer &target, const Quad &quad) const {
    if (m_depth == nullptr || !m_depth->isValid()) {
        return;
    }
    Pass::render(source, target, quad);
    m_depth->unbind(DepthUnit);
}

void FogPass::bindInputs() const {
    m_depth->bind(DepthUnit);
    shader.setMat4(m_uniforms.inverseViewProjection, m_inverseViewProjection);
    shader.setVec3(m_uniforms.cameraPos, m_cameraPos);
    shader.setInt(m_uniforms.mode, m_settings.mode);
    shader.setVec3(m_uniforms.color, m_settings.color);
    shader.setFloat(m_uniforms.density, m_settings.density);
    shader.setFloat(m_uniforms.start, m_settings.start);
    shader.setFloat(m_uniforms.end, m_settings.end);
    shader.setFloat(m_uniforms.falloff, m_settings.falloff);
    shader.setFloat(m_uniforms.baseHeight, m_settings.baseHeight);
}

void FogPass::setDepthTexture(const Texture2D *depth) {
    m_depth = depth;
}

void FogPass::setCamera(const glm::mat4 &inverseViewProjection, const glm::vec3 &position) {
    m_inverseViewProjection = inverseViewProjection;
    m_cameraPos = position;
}

const FogSettings &FogPass::getSettings() const {
    return m_settings;
}

void FogPass::setSettings(const FogSettings &settings) {
    m_settings = settings;
}
