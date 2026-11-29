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

void CameraSystem::load(const Scene &scene, const std::map<std::string, CameraClip> &clips) {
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

    for (const auto &[name, clip] : clips) {
        CameraPath &path = m_paths[name];
        for (const CameraKey &key : clip.keys) {
            path.add(key.time, key.pose);
        }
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
    if (m_controller != nullptr) {
        m_controller->update(m_camera, deltaTime);
    }
}

void CameraSystem::setController(const std::string &name) {
    auto found = m_controllers.find(name);
    if (found == m_controllers.end() || found->second.get() == m_controller) {
        return;
    }
    m_controller = found->second.get();
    m_controller->enter(m_camera);
}

void CameraSystem::setViewpoint(const std::string &name) {
    const CameraPose *pose = findViewpoint(name);
    if (pose != nullptr) {
        setCamera(*pose);
    }
}

void CameraSystem::moveToViewpoint(const std::string &name, float duration) {
    const CameraPose *pose = findViewpoint(name);
    if (pose == nullptr) {
        return;
    }
    CameraPath path;
    path.add(0.0f, m_camera.getPose());
    path.add(duration, *pose);
    startPath(path);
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

void CameraSystem::playPath(const std::string &name) {
    auto found = m_paths.find(name);
    if (found == m_paths.end()) {
        LOG_ERROR("camera: no path named " << name);
        return;
    }
    startPath(found->second);
}

void CameraSystem::startPath(const CameraPath &path) {
    m_pathController.setPath(path);
    m_controller = &m_pathController;
    m_controller->enter(m_camera);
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

bool CameraSystem::isPlayingPath() const {
    return m_controller == &m_pathController && m_pathController.isPlaying();
}
