#include "app.h"
#include "audio/audio.h"

#include "debug/debug.h"
#include "debug/debugui.h"
#include "input/bindings.h"
#include "input/input.h"
#include "screen/hillscreen.h"
#include "screen/roomscreen.h"

static const int WindowWidth = 1280;
static const int WindowHeight = 720;

bool App::initialize() {
    if (!m_window.create(WindowWidth, WindowHeight, "Night Shift")) {
        return false;
    }

    m_sceneRenderer.initialize();
    m_spriteRenderer.initialize();
    m_cursor.initialize();
    Audio::initialize();

    Input::initialize(m_window.getHandle());
    Bindings::setDefaults();
    if (debug::ToolsEnabled) {
        DebugUI::initialize(m_window.getHandle());
    }

    addScreen(std::make_unique<RoomScreen>("room", "scenes/room/looks/retro.json"));
    addScreen(std::make_unique<HillScreen>("hill", "scenes/hill/looks/main.json"));
    m_screens[m_current]->fadeInSound();

    return true;
}

void App::run() {
    double previousTime = m_window.getTime();

    while (m_window.isOpen()) {
        double currentTime = m_window.getTime();
        float deltaTime = static_cast<float>(currentTime - previousTime);
        previousTime = currentTime;

        m_window.pollEvents();
        update(deltaTime);
        render();
        m_window.swapBuffers();
    }
}

void App::update(float deltaTime) {
    Screen &screen = *m_screens[m_current];
    if (debug::ToolsEnabled) {
        DebugUI::update(m_debugContext);
    }
    m_cursor.update(m_window.getSize());
    screen.update(*this, deltaTime, m_cursor.getNdc(), m_window.getAspectRatio());
    m_cursor.setIcon(screen.getInteractionSystem().getIcon());
    Input::endFrame();
}

void App::render() {
    m_window.bind();
    m_sceneRenderer.setViewportSize(m_window.getFramebufferSize());
    m_screens[m_current]->render(m_sceneRenderer);
    if (debug::ToolsEnabled) {
        DebugUI::render(m_debugContext);
    }
    m_cursor.draw(m_spriteRenderer, m_window.getSize());
}

void App::shutdown() {
    if (debug::ToolsEnabled) {
        DebugUI::shutdown();
    }
    Audio::shutdown();
    m_cursor.cleanup();
    m_spriteRenderer.cleanup();
    m_sceneRenderer.cleanup();
    m_meshCache.clear();
    m_textureCache.clear();
    m_window.destroy();
}

void App::setScreen(const std::string &name) {
    for (int i = 0; i < static_cast<int>(m_screens.size()); i++) {
        if (m_screens[i]->getName() == name) {
            m_current = i;
            m_screens[i]->getCameraSystem().setAspectRatio(m_window.getAspectRatio());
            m_screens[i]->transit();
            return;
        }
    }
    LOG_ERROR("no screen named " << name);
}

void App::addScreen(std::unique_ptr<Screen> screen) {
    screen->load(m_meshCache, m_textureCache);
    m_screens.push_back(std::move(screen));
}