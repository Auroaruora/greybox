#pragma once

#include "gl/framebuffer.h"
#include "gl/shaderprogram.h"
#include "render/postprocess/pass.h"

struct KuwaharaSettings {
    float radius = 5.0f;
    float sharpness = 8.0f;
    float smoothing = 2.0f;
    float alignment = 1.0f;
    int scale = 2;
};

class KuwaharaPass : public Pass {
public:
    KuwaharaPass();

    void initialize() override;
    void setSize(int width, int height) override;
    void render(const Texture2D &source, const Framebuffer &target, const Quad &quad) const override;
    void cleanup() override;

    const KuwaharaSettings &getSettings() const;
    void setSettings(const KuwaharaSettings &settings);

private:
    struct Uniforms {
        GLint shrinkTexel = -1;
        GLint shrinkScale = -1;
        GLint structureTexel = -1;
        GLint blurStep = -1;
        GLint smoothing = -1;
        GLint texel = -1;
        GLint radius = -1;
        GLint sharpness = -1;
        GLint alignment = -1;
    };

    void allocate();
    void drawShrink(const Texture2D &source, const Quad &quad) const;
    void drawStructure(const Quad &quad) const;
    void drawBlur(const Framebuffer &input, const Framebuffer &output, const glm::vec2 &step, const Quad &quad) const;
    void drawFilter(const Quad &quad) const;
    void drawGrow(const Framebuffer &target, const Quad &quad) const;

    ShaderProgram m_shrinkShader;
    ShaderProgram m_structureShader;
    ShaderProgram m_blurShader;
    ShaderProgram m_copyShader;
    Framebuffer m_reduced;
    Framebuffer m_structure;
    Framebuffer m_blurredX;
    Framebuffer m_blurred;
    Framebuffer m_filtered;
    Uniforms m_uniforms;
    KuwaharaSettings m_settings;
    glm::ivec2 m_fullSize = glm::ivec2(0);
    glm::vec2 m_sourceTexel = glm::vec2(0.0f);
    glm::vec2 m_reducedTexel = glm::vec2(0.0f);
};
