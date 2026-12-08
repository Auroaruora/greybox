#pragma once

#include "render/postprocess/pass.h"

#include <glm/glm.hpp>

struct FogSettings {
    int mode = 3;
    glm::vec3 color = glm::vec3(0.5f, 0.6f, 0.7f);
    float density = 0.05f;
    float start = 20.0f;
    float end = 200.0f;
    float falloff = 0.15f;
    float baseHeight = 5.0f;
};

class FogPass : public Pass {
public:
    FogPass();

    void initialize() override;
    void render(const Texture2D &source, const Framebuffer &target, const Quad &quad) const override;

    void setDepthTexture(const Texture2D *depth);
    void setCamera(const glm::mat4 &inverseViewProjection, const glm::vec3 &position);
    const FogSettings &getSettings() const;
    void setSettings(const FogSettings &settings);

protected:
    void bindInputs() const override;

private:
    struct Uniforms {
        GLint inverseViewProjection = -1;
        GLint cameraPos = -1;
        GLint mode = -1;
        GLint color = -1;
        GLint density = -1;
        GLint start = -1;
        GLint end = -1;
        GLint falloff = -1;
        GLint baseHeight = -1;
    };

    const Texture2D *m_depth = nullptr;
    Uniforms m_uniforms;
    FogSettings m_settings;
    glm::mat4 m_inverseViewProjection = glm::mat4(1.0f);
    glm::vec3 m_cameraPos = glm::vec3(0.0f);
};
