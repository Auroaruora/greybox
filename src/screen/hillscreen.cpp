#include "hillscreen.h"

#include "app.h"
#include "camera/debugcontroller.h"

static const std::string Room = "room";
static const std::string Tour = "tour";
static const std::string TourBack = "tourBack";
static const std::string Day = "day";
static const std::string DayBack = "dayBack";
static const std::string Breeze = "breeze";
static const KuwaharaSettings Kuwahara = {20.2f, 11.7f, 2.5f, 1.73f, 2};

HillScreen::HillScreen(const std::string &name, const std::string &sceneFile) : Screen(name, sceneFile) {
    m_cameraSystem.add(std::make_unique<DebugController>());
    m_postProfile.kuwahara = Kuwahara;
    m_postProfile.lut = "Meadow";
}

void HillScreen::transit() {
    m_cameraSystem.playPath(m_isReturning ? TourBack : Tour);
    m_animator.playLighting(m_isReturning ? DayBack : Day);
    m_animator.playTransform(Breeze);
    m_animator.update(0.0f, m_scene);
    m_isReturning = !m_isReturning;
    m_isTouring = true;
    fadeInSound();
}

void HillScreen::handleEvents(App &app) {
    if (!m_isTouring) {
        return;
    }
    if (!m_cameraSystem.isPlayingPath()) {
        m_isTouring = false;
        fadeOutSound();
        app.setScreen(Room);
    }
}
