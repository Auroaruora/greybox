#include "pathcontroller.h"

#include <algorithm>

PathController::PathController() : CameraController("path") {
}

void PathController::setPath(const CameraPath &path) {
    m_path = path;
    m_time = 0.0f;
}

CameraPose PathController::getEnterPose(const Camera &camera) const {
    return m_path.getPose(0.0f);
}

void PathController::update(Camera &camera, float deltaTime) {
    if (!isPlaying()) {
        return;
    }
    m_time = std::min(m_time + deltaTime, m_path.getDuration());
    camera.setPose(m_path.getPose(m_time));
}

bool PathController::isPlaying() const {
    return m_time < m_path.getDuration();
}
