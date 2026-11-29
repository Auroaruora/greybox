#pragma once

#include "camera/camera.h"
#include "camera/cameracontroller.h"
#include "camera/camerapath.h"
#include "camera/pathcontroller.h"
#include "utils/animationdata.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

class Scene;

class CameraSystem {
public:
    void add(std::unique_ptr<CameraController> controller);
    void load(const Scene &scene, const std::map<std::string, CameraClip> &clips);
    void update(float deltaTime);
    void setController(const std::string &name);
    void setCamera(const CameraPose &pose);
    void setViewpoint(const std::string &name);
    void moveToViewpoint(const std::string &name, float duration);
    void playPath(const std::string &name);
    void setAspectRatio(float aspectRatio);

    const Camera &getCamera() const;
    const std::string &getControllerName() const;
    std::vector<std::string> getControllerNames() const;
    const std::vector<Viewpoint> &getViewpoints() const;
    bool isPlayingPath() const;

private:
    void reset();
    void startPath(const CameraPath &path);
    const CameraPose *findViewpoint(const std::string &name) const;

    Camera m_camera;
    CameraPose m_startPose;
    std::vector<Viewpoint> m_viewpoints;
    std::map<std::string, CameraPath> m_paths;
    std::map<std::string, std::unique_ptr<CameraController>> m_controllers;
    CameraController *m_controller = nullptr;
    PathController m_pathController;
};
