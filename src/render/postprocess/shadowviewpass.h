#pragma once

#include "render/postprocess/pass.h"

class ShadowPass;

class ShadowViewPass : public Pass {
public:
    ShadowViewPass();

    void initialize() override;
    void render(const Texture2D &source, const Framebuffer &target, const Quad &quad) const override;

    void setShadowPass(const ShadowPass *shadows);
    int getLayer() const;
    void setLayer(int layer);

protected:
    void bindInputs() const override;

private:
    struct Uniforms {
        GLint layer = -1;
        GLint clip = -1;
        GLint isBox = -1;
    };

    const ShadowPass *m_shadows = nullptr;
    Uniforms m_uniforms;
    int m_layer = 0;
};
