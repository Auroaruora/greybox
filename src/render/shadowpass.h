#pragma once

#include "gl/shaderprogram.h"
#include "gl/shadowmap.h"
#include "utils/sceneparser.h"

#include <array>
#include <vector>

struct ShadowSettings {
    bool isEnabled = false;
    int resolution = 1024;
    float normalOffset = 1.5f;
    int softness = 1;
};

struct ShadowLight {
    int firstView = -1;
    glm::vec2 clip = glm::vec2(0.0f, 1.0f);
    float texel = 0.0f;
};

struct ShadowView {
    glm::mat4 matrix = glm::mat4(1.0f);
    glm::vec2 clip = glm::vec2(0.0f, 1.0f);
    bool isBox = false;
};

class ShadowPass {
public:
    static constexpr int MaxLights = 8;
    static constexpr int MaxViews = 16;

    void initialize();
    void render(const RenderData &data);
    void cleanup();

    const ShadowSettings &getSettings() const;
    void setSettings(const ShadowSettings &settings);
    const ShadowMap &getMap() const;
    const ShadowLight &getLight(int index) const;
    const std::vector<ShadowView> &getViews() const;

private:
    struct Uniforms {
        GLint lightSpaceMatrix = -1;
        GLint modelMatrix = -1;
    };

    bool getBounds(const RenderData &data, glm::vec3 &center, float &radius) const;
    void drawShapes(const RenderData &data) const;

    ShaderProgram m_shader;
    ShadowMap m_map;
    Uniforms m_uniforms;
    ShadowSettings m_settings;
    std::array<ShadowLight, MaxLights> m_lights;
    std::vector<ShadowView> m_views;
};
