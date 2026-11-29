#pragma once

#include "camera/cameracontroller.h"
#include "camera/camerapath.h"

class PathController : public CameraController {
public:
    PathController();

    void setPath(const CameraPath &path);
    CameraPose getEnterPose(const Camera &camera) const override;
    void update(Camera &camera, float deltaTime) override;

    bool isPlaying() const;

private:
    CameraPath m_path;
    float m_time = 0.0f;
};
