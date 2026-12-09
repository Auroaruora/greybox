#include "roomscreen.h"

#include "app.h"
#include "audio/audio.h"
#include "camera/debugcontroller.h"
#include "camera/seatedcontroller.h"
#include "debug/debug.h"
#include "input/input.h"
#include "interaction/lightswitch.h"
#include "interaction/monitor.h"
#include "interaction/mug.h"

static const std::string MonitorName = "monitor";
static const std::vector<std::string> MonitorImages = {"ui/monitor/windmill_hill.png", "ui/monitor/windmill_hill_end.png"};
static const int StartImage = 0;
static const int EndImage = 1;
static const std::string Seated = "seated";
static const std::string Hill = "hill";
static const std::string SeatedViewpoint = "Cam_Seated";
static const std::string FocusViewpoint = "Cam_Focus";
static const std::string CanvasViewpoint = "Cam_Canvas";
static const std::string Wake = "wake";
static const std::string Sleep = "sleep";
static const float FocusTime = 0.5f;
static const float PushTime = 0.8f;
static const float PullTime = 2.5f;
static const std::string Morning = "morning";
static const std::string Night = "night";
static const ShadowSettings Shadows = {true, 4096, 4.1f, 3};

RoomScreen::RoomScreen(const std::string &name, const std::string &sceneFile) : Screen(name, sceneFile) {
    m_shadowSettings = Shadows;
    m_postProfile.lut = "Interior";
    m_cameraSystem.add(std::make_unique<SeatedController>());
    if (debug::ToolsEnabled) {
        m_cameraSystem.add(std::make_unique<DebugController>());
    }

    m_interactionSystem.add(std::make_unique<LightSwitch>("deskLamp", "Light_Lamp"));
    m_interactionSystem.add(std::make_unique<Mug>("mug"));
    std::unique_ptr<Monitor> monitor = std::make_unique<Monitor>(MonitorName, MonitorImages);
    m_monitor = monitor.get();
    m_interactionSystem.add(std::move(monitor));
}

void RoomScreen::initialize() {
    Audio::setState(getName(), Night, 0.0f);
}

void RoomScreen::transit() {
    m_monitor->showImage(m_scene, m_isHillAtEnd ? EndImage : StartImage);
    m_cameraSystem.setViewpoint(CanvasViewpoint);
    m_cameraSystem.moveToViewpoint(FocusViewpoint, PullTime);
    m_animator.playLighting(m_isHillAtEnd ? Wake : Sleep);
    m_animator.update(0.0f, m_scene);
    m_state = State::Returning;
    Audio::setState(getName(), m_isHillAtEnd ? Morning : Night, 0.0f);
    fadeInSound();
}

void RoomScreen::handleEvents(App &app) {
    switch (m_state) {
    case State::Seated:
        if (m_interactionSystem.isClicked(MonitorName)) {
            m_cameraSystem.moveToViewpoint(FocusViewpoint, FocusTime);
            m_state = State::Focusing;
        }
        break;
    case State::Focusing:
    case State::Returning:
        if (!m_cameraSystem.isPlayingPath()) {
            m_state = State::Focused;
        }
        break;
    case State::Focused:
        if (m_interactionSystem.isClicked(MonitorName)) {
            m_isHillAtEnd = !m_isHillAtEnd;
            m_cameraSystem.moveToViewpoint(CanvasViewpoint, PushTime);
            fadeOutSound();
            m_state = State::Pushing;
        } else if (Input::getButtonDown(Action::Back)) {
            m_cameraSystem.moveToViewpoint(SeatedViewpoint, FocusTime);
            m_state = State::Unfocusing;
        }
        break;
    case State::Unfocusing:
        if (!m_cameraSystem.isPlayingPath()) {
            m_cameraSystem.setController(Seated);
            m_state = State::Seated;
        }
        break;
    case State::Pushing:
        if (!m_cameraSystem.isPlayingPath()) {
            app.setScreen(Hill);
            m_state = State::Away;
        }
        break;
    case State::Away:
        break;
    }
}
