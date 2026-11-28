#include "kuwaharapass.h"

#include <algorithm>

static const std::string Name = "Kuwahara";
static const std::string ShrinkPath = "shaders/kuwahara/shrink.frag";
static const std::string StructurePath = "shaders/kuwahara/structure.frag";
static const std::string BlurPath = "shaders/kuwahara/blur.frag";
static const std::string FilterPath = "shaders/kuwahara/kuwahara.frag";
static const std::string CopyPath = "shaders/copy.frag";
static const int SourceUnit = 0;
static const int StructureUnit = 1;

KuwaharaPass::KuwaharaPass() : Pass(Name, FilterPath) {
}

void KuwaharaPass::initialize() {
    Pass::initialize();
    loadShader(m_shrinkShader, ShrinkPath);
    loadShader(m_structureShader, StructurePath);
    loadShader(m_blurShader, BlurPath);
    loadShader(m_copyShader, CopyPath);
    m_uniforms.shrinkTexel = m_shrinkShader.getLocation("sourceTexel");
    m_uniforms.shrinkScale = m_shrinkShader.getLocation("scale");
    m_uniforms.structureTexel = m_structureShader.getLocation("texelSize");
    m_uniforms.blurStep = m_blurShader.getLocation("texelStep");
    m_uniforms.smoothing = m_blurShader.getLocation("smoothing");

    shader.bind();
    shader.setInt(shader.getLocation("structureTexture"), StructureUnit);
    m_uniforms.texel = shader.getLocation("texelSize");
    m_uniforms.radius = shader.getLocation("radius");
    m_uniforms.sharpness = shader.getLocation("sharpness");
    m_uniforms.alignment = shader.getLocation("alignment");
    shader.unbind();
}

void KuwaharaPass::setSize(int width, int height) {
    m_fullSize = glm::ivec2(width, height);
    allocate();
}

void KuwaharaPass::allocate() {
    if (m_fullSize.x <= 0 || m_fullSize.y <= 0) {
        return;
    }
    int scale = std::max(m_settings.scale, 1);
    int width = std::max(m_fullSize.x / scale, 1);
    int height = std::max(m_fullSize.y / scale, 1);
    m_reduced.create(width, height);
    m_structure.create(width, height, TextureFormat::Rgba16F);
    m_blurredX.create(width, height, TextureFormat::Rgba16F);
    m_blurred.create(width, height, TextureFormat::Rgba16F);
    m_filtered.create(width, height);
    m_sourceTexel = 1.0f / glm::vec2(m_fullSize);
    m_reducedTexel = 1.0f / glm::vec2(width, height);
}

void KuwaharaPass::render(const Texture2D &source, const Framebuffer &target, const Quad &quad) const {
    if (!m_shrinkShader.isValid() || !m_structureShader.isValid() || !m_blurShader.isValid() ||
        !m_copyShader.isValid() || !m_filtered.isValid()) {
        return;
    }
    drawShrink(source, quad);
    drawStructure(quad);
    drawBlur(m_structure, m_blurredX, glm::vec2(m_reducedTexel.x, 0.0f), quad);
    drawBlur(m_blurredX, m_blurred, glm::vec2(0.0f, m_reducedTexel.y), quad);
    drawFilter(quad);
    drawGrow(target, quad);
}

void KuwaharaPass::drawShrink(const Texture2D &source, const Quad &quad) const {
    m_reduced.bind();
    m_shrinkShader.bind();
    m_shrinkShader.setVec2(m_uniforms.shrinkTexel, m_sourceTexel);
    m_shrinkShader.setInt(m_uniforms.shrinkScale, std::max(m_settings.scale, 1));
    source.bind(SourceUnit);
    quad.draw();
    source.unbind(SourceUnit);
    m_shrinkShader.unbind();
}

void KuwaharaPass::drawStructure(const Quad &quad) const {
    m_structure.bind();
    m_structureShader.bind();
    m_structureShader.setVec2(m_uniforms.structureTexel, m_reducedTexel);
    m_reduced.getTexture().bind(SourceUnit);
    quad.draw();
    m_reduced.getTexture().unbind(SourceUnit);
    m_structureShader.unbind();
}

void KuwaharaPass::drawBlur(const Framebuffer &input, const Framebuffer &output, const glm::vec2 &step, const Quad &quad) const {
    output.bind();
    m_blurShader.bind();
    m_blurShader.setVec2(m_uniforms.blurStep, step);
    m_blurShader.setFloat(m_uniforms.smoothing, m_settings.smoothing);
    input.getTexture().bind(SourceUnit);
    quad.draw();
    input.getTexture().unbind(SourceUnit);
    m_blurShader.unbind();
}

void KuwaharaPass::drawFilter(const Quad &quad) const {
    m_filtered.bind();
    shader.bind();
    shader.setVec2(m_uniforms.texel, m_reducedTexel);
    shader.setFloat(m_uniforms.radius, m_settings.radius / static_cast<float>(std::max(m_settings.scale, 1)));
    shader.setFloat(m_uniforms.sharpness, m_settings.sharpness);
    shader.setFloat(m_uniforms.alignment, m_settings.alignment);
    m_reduced.getTexture().bind(SourceUnit);
    m_blurred.getTexture().bind(StructureUnit);
    quad.draw();
    m_blurred.getTexture().unbind(StructureUnit);
    m_reduced.getTexture().unbind(SourceUnit);
    shader.unbind();
}

void KuwaharaPass::drawGrow(const Framebuffer &target, const Quad &quad) const {
    target.bind();
    m_copyShader.bind();
    m_filtered.getTexture().bind(SourceUnit);
    quad.draw();
    m_filtered.getTexture().unbind(SourceUnit);
    m_copyShader.unbind();
}

void KuwaharaPass::cleanup() {
    m_shrinkShader.cleanup();
    m_structureShader.cleanup();
    m_blurShader.cleanup();
    m_copyShader.cleanup();
    m_reduced.cleanup();
    m_structure.cleanup();
    m_blurredX.cleanup();
    m_blurred.cleanup();
    m_filtered.cleanup();
    Pass::cleanup();
}

const KuwaharaSettings &KuwaharaPass::getSettings() const {
    return m_settings;
}

void KuwaharaPass::setSettings(const KuwaharaSettings &settings) {
    bool isResized = settings.scale != m_settings.scale;
    m_settings = settings;
    if (isResized) {
        allocate();
    }
}
