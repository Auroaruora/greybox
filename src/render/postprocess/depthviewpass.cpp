#include "depthviewpass.h"

static const std::string Name = "Depth view";
static const std::string FragmentPath = "shaders/depthview.frag";
static const int DepthUnit = 1;

DepthViewPass::DepthViewPass() : Pass(Name, FragmentPath) {
}

void DepthViewPass::initialize() {
    Pass::initialize();
    m_uniforms.mode = shader.getLocation("mode");
    m_uniforms.nearPlane = shader.getLocation("nearPlane");
    m_uniforms.farPlane = shader.getLocation("farPlane");
    m_uniforms.range = shader.getLocation("range");

    shader.bind();
    shader.setInt(shader.getLocation("sceneDepth"), DepthUnit);
    shader.unbind();
}

void DepthViewPass::render(const Texture2D &source, const Framebuffer &target, const Quad &quad) const {
    if (m_depth == nullptr || !m_depth->isValid()) {
        return;
    }
    Pass::render(source, target, quad);
    m_depth->unbind(DepthUnit);
}

void DepthViewPass::bindInputs() const {
    m_depth->bind(DepthUnit);
    shader.setInt(m_uniforms.mode, m_settings.mode);
    shader.setFloat(m_uniforms.nearPlane, m_near);
    shader.setFloat(m_uniforms.farPlane, m_far);
    shader.setFloat(m_uniforms.range, m_settings.range);
}

void DepthViewPass::setDepthTexture(const Texture2D *depth) {
    m_depth = depth;
}

void DepthViewPass::setClipPlanes(float nearPlane, float farPlane) {
    m_near = nearPlane;
    m_far = farPlane;
}

const DepthViewSettings &DepthViewPass::getSettings() const {
    return m_settings;
}

void DepthViewPass::setSettings(const DepthViewSettings &settings) {
    m_settings = settings;
}
