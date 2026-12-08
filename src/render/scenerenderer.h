#pragma once

#include "camera/camera.h"
#include "render/postprocess/depthviewpass.h"
#include "render/postprocess/fogpass.h"
#include "render/postprocess/kuwaharapass.h"
#include "render/postprocess/postprocessor.h"
#include "render/postprocess/postprofile.h"
#include "render/shadingprogram.h"
#include "render/shadowpass.h"
#include "gl/quad.h"
#include "gl/shaderprogram.h"
#include "utils/sceneparser.h"

#include <map>
#include <memory>

class SceneRenderer {
public:
    void initialize();
    void setViewportSize(const glm::ivec2 &size);
    void usePostProfile(const PostProfile *profile);
    void useShadowSettings(const ShadowSettings *settings);
    void render(const Camera &camera, const RenderData &data);
    void cleanup();

    PostProcessor &getPostProcessor();
    ShadowPass &getShadowPass();
    NormalMapSettings &getNormalMapSettings();

private:
    struct SkyUniforms {
        GLint inverseViewProjection = -1;
        GLint cameraPos = -1;
        GLint zenith = -1;
        GLint horizon = -1;
    };

    void loadSky();
    void drawSky(const Camera &camera, const RenderData &data) const;
    void drawScene(const Camera &camera, const RenderData &data);
    ShadingProgram *getProgram(ShadingModel shading);

    std::map<ShadingModel, std::unique_ptr<ShadingProgram>> m_programs;
    ShaderProgram m_skyShader;
    Quad m_skyQuad;
    SkyUniforms m_skyUniforms;
    PostProcessor m_postProcessor;
    ShadowPass m_shadowPass;
    NormalMapSettings m_normalMapSettings;
    KuwaharaPass *m_kuwahara = nullptr;
    DepthViewPass *m_depthView = nullptr;
    FogPass *m_fog = nullptr;
    const PostProfile *m_postProfile = nullptr;
    const ShadowSettings *m_shadowSettings = nullptr;
    glm::ivec2 m_viewportSize = glm::ivec2(0);
};
