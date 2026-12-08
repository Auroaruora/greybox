#pragma once

#include "render/postprocess/pass.h"

struct DepthViewSettings {
    int mode = 0;
    float range = 6.0f;
};

class DepthViewPass : public Pass {
public:
    DepthViewPass();

    void initialize() override;
    void render(const Texture2D &source, const Framebuffer &target, const Quad &quad) const override;

    void setDepthTexture(const Texture2D *depth);
    void setClipPlanes(float nearPlane, float farPlane);
    const DepthViewSettings &getSettings() const;
    void setSettings(const DepthViewSettings &settings);

protected:
    void bindInputs() const override;

private:
    struct Uniforms {
        GLint mode = -1;
        GLint nearPlane = -1;
        GLint farPlane = -1;
        GLint range = -1;
    };

    const Texture2D *m_depth = nullptr;
    Uniforms m_uniforms;
    DepthViewSettings m_settings;
    float m_near = 0.1f;
    float m_far = 100.0f;
};
