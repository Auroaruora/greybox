#pragma once

#include "screen/screen.h"

class Monitor;

class RoomScreen : public Screen {
public:
    RoomScreen(const std::string &name, const std::string &sceneFile);

    void enter() override;

protected:
    void handleEvents(App &app) override;

private:
    enum class State {
        Seated,
        Focusing,
        Focused,
        Unfocusing,
        Pushing,
        Away,
        Returning,
    };

    bool isMonitorClicked() const;

    Monitor *m_monitor = nullptr;
    State m_state = State::Seated;
    bool m_isHillAtEnd = false;
};
