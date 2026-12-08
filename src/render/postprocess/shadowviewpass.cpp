#include "shadowviewpass.h"

#include "render/shadowpass.h"

static const std::string Name = "Shadow view";
static const std::string FragmentPath = "shaders/shadowview.frag";
static const int ShadowMapUnit = 1;
static const int NoLayer = -1;

ShadowViewPass::ShadowViewPass() : Pass(Name, FragmentPath) {
}

void ShadowViewPass::initialize() {
    Pass::initialize();
    m_uniforms.layer = shader.getLocation("layer");
    m_uniforms.clip = shader.getLocation("clip");
    m_uniforms.isBox = shader.getLocation("isBox");

    shader.bind();
    shader.setInt(shader.getLocation("shadowMaps"), ShadowMapUnit);
    shader.unbind();
}

void ShadowViewPass::render(const Texture2D &source, const Framebuffer &target, const Quad &quad) const {
    if (m_shadows == nullptr) {
        return;
    }
    Pass::render(source, target, quad);
    m_shadows->getMap().unbindTexture(ShadowMapUnit);
}

void ShadowViewPass::bindInputs() const {
    m_shadows->getMap().bindTexture(ShadowMapUnit);
    const std::vector<ShadowView> &views = m_shadows->getViews();
    if (m_layer < 0 || m_layer >= static_cast<int>(views.size())) {
        shader.setInt(m_uniforms.layer, NoLayer);
        return;
    }
    shader.setInt(m_uniforms.layer, m_layer);
    shader.setVec2(m_uniforms.clip, views[m_layer].clip);
    shader.setInt(m_uniforms.isBox, views[m_layer].isBox ? 1 : 0);
}

void ShadowViewPass::setShadowPass(const ShadowPass *shadows) {
    m_shadows = shadows;
}

int ShadowViewPass::getLayer() const {
    return m_layer;
}

void ShadowViewPass::setLayer(int layer) {
    m_layer = layer;
}
