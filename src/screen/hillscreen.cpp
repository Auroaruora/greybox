#include "hillscreen.h"

#include "app.h"
#include "camera/debugcontroller.h"
#include "utils/camerapathreader.h"

static const std::string TourFile = "scenes/hill/tour.json";
static const std::string Room = "room";
static const KuwaharaSettings Kuwahara = {20.2f, 11.7f, 2.5f, 1.73f, 2};

HillScreen::HillScreen(const std::string &name, const std::string &sceneFile) : Screen(name, sceneFile) {
    m_cameraSystem.add(std::make_unique<DebugController>());
    m_postProfile.kuwahara = Kuwahara;

    std::vector<CameraKey> keys;
    CameraPathReader::load(TourFile, keys);
    for (const CameraKey &key : keys) {
        m_tour.add(key.time, key.pose);
    }
    m_returnTour = m_tour.reversed();
}

void HillScreen::enter() {
    const CameraPath &tour = m_isReturning ? m_returnTour : m_tour;
    m_motions.setRate(m_isReturning ? -1.0f : 1.0f);
    m_motions.setTime(m_scene, m_isReturning ? tour.getDuration() : 0.0f);
    m_cameraSystem.playPath(tour);
    m_isReturning = !m_isReturning;
    m_isTouring = true;
}

void HillScreen::handleEvents(App &app) {
    if (!m_isTouring) {
        return;
    }
    if (!m_cameraSystem.isMoving()) {
        m_isTouring = false;
        app.setScreen(Room);
    }
}
