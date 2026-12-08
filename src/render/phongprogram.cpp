#include "phongprogram.h"

static const std::string FragmentPath = "shaders/phong.frag";
static const int NormalMapUnit = 2;

PhongProgram::PhongProgram() : ShadingProgram(FragmentPath) {
}

void PhongProgram::loadUniforms() {
    m_uniforms.ka = m_shader.getLocation("ka");
    m_uniforms.kd = m_shader.getLocation("kd");
    m_uniforms.ks = m_shader.getLocation("ks");
    m_uniforms.ambientLight = m_shader.getLocation("ambientLight");
    m_uniforms.cDiffuse = m_shader.getLocation("cDiffuse");
    m_uniforms.cSpecular = m_shader.getLocation("cSpecular");
    m_uniforms.cEmissive = m_shader.getLocation("cEmissive");
    m_uniforms.shininess = m_shader.getLocation("shininess");
    m_uniforms.cameraPos = m_shader.getLocation("cameraPos");
    m_uniforms.normalMap = m_shader.getLocation("normalMap");
    m_uniforms.useNormalMap = m_shader.getLocation("useNormalMap");
    m_uniforms.normalStrength = m_shader.getLocation("normalStrength");
    m_uniforms.normalRepeat = m_shader.getLocation("normalRepeat");
    m_shader.bind();
    m_shader.setInt(m_uniforms.normalMap, NormalMapUnit);
    m_shader.unbind();
}

void PhongProgram::setSceneData(const RenderData &data) {
    const SceneGlobalData &globalData = data.globalData;
    m_shader.setFloat(m_uniforms.ka, globalData.ka);
    m_shader.setFloat(m_uniforms.kd, globalData.kd);
    m_shader.setFloat(m_uniforms.ks, globalData.ks);
    m_shader.setVec3(m_uniforms.ambientLight, globalData.ambientLight);
}

void PhongProgram::setMaterial(const RenderShapeData &shape) {
    const SceneMaterial &material = shape.primitive.material;
    m_shader.setVec3(m_uniforms.cDiffuse, glm::vec3(material.cDiffuse));
    m_shader.setVec3(m_uniforms.cSpecular, glm::vec3(material.cSpecular));
    m_shader.setVec3(m_uniforms.cEmissive, shape.emissiveEnabled ? glm::vec3(material.cEmissive) : glm::vec3(0.0f));
    m_shader.setFloat(m_uniforms.shininess, material.shininess);
    setNormalMap(shape);
}

void PhongProgram::setNormalMapping(const NormalMapSettings &settings) {
    m_isNormalMapping = settings.isEnabled;
    m_shader.setFloat(m_uniforms.normalStrength, settings.strength);
}

void PhongProgram::setNormalMap(const RenderShapeData &shape) {
    bool isUsed = m_isNormalMapping && shape.normalMap != nullptr;
    m_shader.setInt(m_uniforms.useNormalMap, isUsed ? 1 : 0);
    if (!isUsed) {
        bindPlaceholder(NormalMapUnit);
        return;
    }
    const SceneFileMap &map = shape.primitive.material.bumpMap;
    m_shader.setVec2(m_uniforms.normalRepeat, glm::vec2(map.repeatU, map.repeatV));
    bindTexture(*shape.normalMap, NormalMapUnit);
}

void PhongProgram::setCamera(const Camera &camera) {
    ShadingProgram::setCamera(camera);
    m_shader.setVec3(m_uniforms.cameraPos, camera.getPose().position);
}
