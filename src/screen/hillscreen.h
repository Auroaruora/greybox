#pragma once

#include "screen/screen.h"

class HillScreen : public Screen {
public:
    HillScreen(const std::string &name, const std::string &sceneFile);

    void transit() override;

protected:
    void handleEvents(App &app) override;

private:
    bool m_isTouring = false;
    bool m_isReturning = false;
};
