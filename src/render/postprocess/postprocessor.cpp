#include "postprocessor.h"

#include <utility>

void PostProcessor::initialize() {
    m_fullscreenQuad.create();
    Pass::loadShader(m_copyShader, "shaders/copy.frag");
}

void PostProcessor::addPass(std::unique_ptr<Pass> pass) {
    pass->initialize();
    m_passes.push_back(std::move(pass));
}

void PostProcessor::movePass(int from, int to) {
    int count = static_cast<int>(m_passes.size());
    if (from < 0 || from >= count || to < 0 || to >= count) {
        return;
    }
    std::swap(m_passes[from], m_passes[to]);
}

void PostProcessor::setSize(int width, int height) {
    if (width == m_sceneBuffer.getWidth() && height == m_sceneBuffer.getHeight()) {
        return;
    }
    m_sceneBuffer.create(width, height, DepthMode::Texture);
    m_buffers[0].create(width, height);
    m_buffers[1].create(width, height);
    for (std::unique_ptr<Pass> &pass : m_passes) {
        pass->setSize(width, height);
    }
}

void PostProcessor::begin() const {
    m_sceneBuffer.bind();
}

void PostProcessor::end(const glm::ivec2 &screenSize) const {
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);

    const Framebuffer *source = &m_sceneBuffer;
    int next = 0;
    for (const std::unique_ptr<Pass> &pass : m_passes) {
        if (!pass->isEnabled || !pass->shader.isValid()) {
            continue;
        }
        const Framebuffer &target = m_buffers[next];
        pass->render(source->getTexture(), target, m_fullscreenQuad);
        source = &target;
        next = 1 - next;
    }

    source->unbind();
    glViewport(0, 0, screenSize.x, screenSize.y);
    paintTexture(source->getTexture(), m_copyShader);
}

void PostProcessor::paintTexture(const Texture2D &texture, const ShaderProgram &shader) const {
    shader.bind();
    texture.bind(0);
    m_fullscreenQuad.draw();
    texture.unbind(0);
    shader.unbind();
}

void PostProcessor::cleanup() {
    for (std::unique_ptr<Pass> &pass : m_passes) {
        pass->cleanup();
    }
    m_passes.clear();

    m_copyShader.cleanup();
    m_fullscreenQuad.cleanup();
    m_sceneBuffer.cleanup();
    for (Framebuffer &buffer : m_buffers) {
        buffer.cleanup();
    }
}

const std::vector<std::unique_ptr<Pass>> &PostProcessor::getPasses() const {
    return m_passes;
}

const Texture2D &PostProcessor::getSceneDepth() const {
    return m_sceneBuffer.getDepthTexture();
}
