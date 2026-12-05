#pragma once

#include "utils/audiodata.h"

#include <optional>
#include <string>
#include <vector>

class Camera;
class Scene;

struct AudioStateInfo {
    std::string name;
    float fade = 0.0f;
};

struct AudioLoopInfo {
    std::string name;
    bool isPlaying = false;
    float volume = 1.0f;
    float gain = 0.0f;
    std::optional<float> distance;
};

struct AudioEffectInfo {
    std::string name;
    float sincePlayed = 0.0f;
};

struct AudioDebugInfo {
    float fade = 0.0f;
    std::vector<AudioStateInfo> states;
    std::vector<AudioLoopInfo> loops;
    std::vector<AudioEffectInfo> effects;
};

class Audio {
public:
    static bool initialize();
    static void shutdown();

    static void loadSound(const std::string &sceneName, const AudioData &data, const Scene &scene);
    static void play(const std::string &effect);
    static void setListener(const std::string &sceneName, const Camera &camera);
    static void fadeSound(const std::string &sceneName, float volume, float seconds);
    static void setState(const std::string &sceneName, const std::string &stateName, float seconds);

    static AudioDebugInfo getDebugInfo(const std::string &sceneName);
    static void setLoopVolume(const std::string &sceneName, const std::string &loop, float volume);
};
