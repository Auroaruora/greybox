#include "pass.h"

#include "utils/shaderloader.h"

static const std::string VertexPath = "shaders/fullscreen.vert";
static const int SourceUnit = 0;

Pass::Pass(const std::string &name, const std::string &fragmentPath)
    : name(name), fragmentPath(fragmentPath) {
}

void Pass::loadShader(ShaderProgram &shader, const std::string &fragmentPath) {
    ShaderLoader::load(shader, VertexPath, fragmentPath);
    shader.bind();
    shader.setInt(shader.getLocation("sourceTexture"), SourceUnit);
    shader.unbind();
}

void Pass::initialize() {
    loadShader(shader, fragmentPath);
}

void Pass::setSize(int width, int height) {
}

void Pass::render(const Texture2D &source, const Framebuffer &target, const Quad &quad) const {
    target.bind();
    shader.bind();
    source.bind(0);
    bindInputs();
    quad.draw();
    source.unbind(0);
    shader.unbind();
}

void Pass::cleanup() {
    shader.cleanup();
}

void Pass::bindInputs() const {
}
