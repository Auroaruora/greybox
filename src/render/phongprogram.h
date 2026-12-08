#pragma once

#include "render/shadingprogram.h"

class PhongProgram : public ShadingProgram {
public:
    PhongProgram();

    void setNormalMapping(const NormalMapSettings &settings) override;

protected:
    void loadUniforms() override;
    void setSceneData(const RenderData &data) override;
    void setMaterial(const RenderShapeData &shape) override;
    void setCamera(const Camera &camera) override;

private:
    struct Uniforms {
        GLint ka = -1;
        GLint kd = -1;
        GLint ks = -1;
        GLint ambientLight = -1;
        GLint cDiffuse = -1;
        GLint cSpecular = -1;
        GLint cEmissive = -1;
        GLint shininess = -1;
        GLint cameraPos = -1;
        GLint normalMap = -1;
        GLint useNormalMap = -1;
        GLint normalStrength = -1;
        GLint normalRepeat = -1;
    };

    void setNormalMap(const RenderShapeData &shape);

    Uniforms m_uniforms;
    bool m_isNormalMapping = true;
};
