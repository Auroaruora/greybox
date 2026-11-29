#include "camerasystem.h"

#include "debug/debug.h"
#include "screen/scene.h"

#include <algorithm>
#include <utility>

void CameraSystem::add(std::unique_ptr<CameraController> controller) {
    CameraController *added = controller.get();
    if (m_controller == nullptr) {
        m_controller = added;
    }
    m_controllers[added->getName()] = std::move(controller);
}

void CameraSystem::load(const Scene &scene) {
    const SceneCameraData &data = scene.getCameraData();
    m_startPose.position = glm::vec3(data.pos);
    m_startPose.look = glm::vec3(data.look);
    m_startPose.up = glm::vec3(data.up);
    m_startPose.heightAngle = data.heightAngle;
    m_camera.setFar(data.far);

    m_viewpoints = scene.getViewpoints();
    for (auto &[name, controller] : m_controllers) {
        controller->load(m_viewpoints);
    }
    reset();
}

void CameraSystem::reset() {
    setCamera(m_startPose);
    for (auto &[name, controller] : m_controllers) {
        controller->reset(m_camera);
    }
}

void CameraSystem::update(float deltaTime) {
    if (m_pathPlayer.isPlaying()) {
        m_pathPlayer.update(m_camera, deltaTime);
        if (!m_pathPlayer.isPlaying() && m_isEnteringController) {
            m_isEnteringController = false;
            m_controller->enter(m_camera);
        }
        return;
    }
    if (m_controller != nullptr) {
        m_controller->update(m_camera, deltaTime);
    }
}

void CameraSystem::setController(const std::string &name, float transitionTime) {
    auto found = m_controllers.find(name);
    if (found == m_controllers.end()) {
        return;
    }
    CameraController *controller = found->second.get();
    if (isMoving() || controller == m_controller) {
        return;
    }
    m_controller = controller;

    if (transitionTime > 0.0f) {
        CameraPath path;
        path.add(0.0f, m_camera.getPose());
        path.add(transitionTime, m_controller->getEnterPose(m_camera));
        m_pathPlayer.play(std::move(path));
        m_isEnteringController = true;
        return;
    }
    m_controller->enter(m_camera);
}

void CameraSystem::moveTo(const CameraPose &pose, float duration) {
    CameraPath path;
    path.add(0.0f, m_camera.getPose());
    path.add(duration, pose);
    playPath(path);
}

void CameraSystem::setViewpoint(const std::string &name) {
    const CameraPose *pose = findViewpoint(name);
    if (pose != nullptr) {
        setCamera(*pose);
    }
}

void CameraSystem::moveToViewpoint(const std::string &name, float duration) {
    const CameraPose *pose = findViewpoint(name);
    if (pose != nullptr) {
        moveTo(*pose, duration);
    }
}

const CameraPose *CameraSystem::findViewpoint(const std::string &name) const {
    auto found = std::find_if(m_viewpoints.begin(), m_viewpoints.end(), [&name](const Viewpoint &viewpoint) {
        return viewpoint.name == name;
    });
    if (found == m_viewpoints.end()) {
        LOG_INFO("camera: no viewpoint named " << name);
        return nullptr;
    }
    return &found->pose;
}

void CameraSystem::playPath(const CameraPath &path) {
    m_controller = nullptr;
    m_isEnteringController = false;
    m_camera.setPose(path.getPose(0.0f));
    m_pathPlayer.play(path);
}

void CameraSystem::setCamera(const CameraPose &pose) {
    m_camera.setPose(pose);
}

void CameraSystem::setAspectRatio(float aspectRatio) {
    m_camera.setAspectRatio(aspectRatio);
}

const Camera &CameraSystem::getCamera() const {
    return m_camera;
}

const std::string &CameraSystem::getControllerName() const {
    static const std::string None;
    return m_controller != nullptr ? m_controller->getName() : None;
}

std::vector<std::string> CameraSystem::getControllerNames() const {
    std::vector<std::string> names;
    for (const auto &[name, controller] : m_controllers) {
        names.push_back(name);
    }
    return names;
}

const std::vector<Viewpoint> &CameraSystem::getViewpoints() const {
    return m_viewpoints;
}

bool CameraSystem::isMoving() const {
    return m_pathPlayer.isPlaying();
}
