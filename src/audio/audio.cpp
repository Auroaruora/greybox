#include "audio.h"

#include "camera/camera.h"
#include "debug/debug.h"
#include "screen/scene.h"
#include "utils/paths.h"

#include <miniaudio.h>

#include <algorithm>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <vector>

struct AudioEffect {
    std::vector<std::unique_ptr<ma_sound>> voices;
    size_t next = 0;
    std::optional<ma_uint64> playedAt;
};

struct AudioLoop {
    std::string name;
    std::unique_ptr<ma_sound> sound;
    int state = -1;
    std::optional<glm::vec3> position;
    float minDistance = 1.0f;
    float maxDistance = 10.0f;
};

struct AudioScene {
    ma_uint32 listener = 0;
    std::unique_ptr<ma_sound_group> bus;
    std::vector<std::string> stateNames;
    std::vector<std::unique_ptr<ma_sound_group>> states;
    std::vector<AudioLoop> loops;
};

static const int EffectVoices = 3;
static const float Silence = 0.0005f;
static const float MinDistanceGap = 0.001f;
static const ma_uint64 NoStopTime = ~static_cast<ma_uint64>(0);

static std::unique_ptr<ma_engine> s_engine;
static std::map<std::string, AudioEffect> s_effects;
static std::map<std::string, AudioScene> s_scenes;

static ma_uint64 toMilliseconds(float seconds) {
    return static_cast<ma_uint64>(std::max(seconds, 0.0f) * 1000.0f);
}

static std::unique_ptr<ma_sound_group> createBus(ma_sound_group *parent) {
    auto bus = std::make_unique<ma_sound_group>();
    if (ma_sound_group_init(s_engine.get(), 0, parent, bus.get()) != MA_SUCCESS) {
        return nullptr;
    }
    ma_sound_group_set_fade_in_milliseconds(bus.get(), 0.0f, 0.0f, 0);
    return bus;
}

static std::unique_ptr<ma_sound> createSound(const std::string &file, ma_uint32 flags, ma_sound_group *bus) {
    auto sound = std::make_unique<ma_sound>();
    std::string path = Paths::getAssetPath(file);
    if (ma_sound_init_from_file(s_engine.get(), path.c_str(), flags, bus, nullptr, sound.get()) != MA_SUCCESS) {
        LOG_ERROR("failed to load audio " << file);
        return nullptr;
    }
    return sound;
}

static void loadEffect(const std::string &name, const AudioEffectSource &source) {
    if (s_effects.contains(name)) {
        return;
    }
    AudioEffect effect;
    for (int i = 0; i < EffectVoices; i++) {
        std::unique_ptr<ma_sound> voice = createSound(source.file, MA_SOUND_FLAG_DECODE | MA_SOUND_FLAG_NO_SPATIALIZATION, nullptr);
        if (voice == nullptr) {
            break;
        }
        ma_sound_set_volume(voice.get(), source.volume);
        effect.voices.push_back(std::move(voice));
    }
    if (!effect.voices.empty()) {
        s_effects[name] = std::move(effect);
    }
}

static std::optional<glm::vec3> findPosition(const std::string &name, const AudioLoopSource &source, const Scene &scene) {
    if (source.attach.empty()) {
        return source.position;
    }
    const glm::mat4 *transform = scene.getObjectTransform(source.attach);
    if (transform == nullptr) {
        LOG_ERROR("audio " << name << ": no object named " << source.attach);
        return std::nullopt;
    }
    return glm::vec3(*transform * glm::vec4(source.position.value_or(glm::vec3(0.0f)), 1.0f));
}

static int findState(AudioScene &audioScene, const std::string &stateName) {
    if (stateName.empty()) {
        return -1;
    }
    auto found = std::find(audioScene.stateNames.begin(), audioScene.stateNames.end(), stateName);
    if (found != audioScene.stateNames.end()) {
        return static_cast<int>(found - audioScene.stateNames.begin());
    }
    std::unique_ptr<ma_sound_group> bus = createBus(audioScene.bus.get());
    if (bus == nullptr) {
        return -1;
    }
    audioScene.stateNames.push_back(stateName);
    audioScene.states.push_back(std::move(bus));
    return static_cast<int>(audioScene.states.size()) - 1;
}

static float getAttenuation(const AudioLoop &loop, float distance) {
    float clamped = std::clamp(distance, loop.minDistance, loop.maxDistance);
    return 1.0f - (clamped - loop.minDistance) / (loop.maxDistance - loop.minDistance);
}

static void loadLoop(AudioScene &audioScene, const std::string &name, const AudioLoopSource &source, const Scene &scene) {
    std::optional<glm::vec3> position = findPosition(name, source, scene);
    ma_uint32 flags = MA_SOUND_FLAG_STREAM;
    if (!position.has_value()) {
        flags |= MA_SOUND_FLAG_NO_SPATIALIZATION;
    }
    AudioLoop loop;
    loop.name = name;
    loop.state = findState(audioScene, source.state);
    loop.position = position;
    loop.minDistance = source.minDistance;
    loop.maxDistance = std::max(source.maxDistance, source.minDistance + MinDistanceGap);
    ma_sound_group *bus = loop.state >= 0 ? audioScene.states[loop.state].get() : audioScene.bus.get();
    loop.sound = createSound(source.file, flags, bus);
    if (loop.sound == nullptr) {
        return;
    }
    ma_sound *sound = loop.sound.get();
    ma_sound_set_looping(sound, MA_TRUE);
    ma_sound_set_volume(sound, source.volume);
    if (position.has_value()) {
        ma_sound_set_pinned_listener_index(sound, audioScene.listener);
        ma_sound_set_position(sound, position->x, position->y, position->z);
        ma_sound_set_attenuation_model(sound, ma_attenuation_model_linear);
        ma_sound_set_min_distance(sound, loop.minDistance);
        ma_sound_set_max_distance(sound, loop.maxDistance);
        ma_sound_set_doppler_factor(sound, 0.0f);
    }
    audioScene.loops.push_back(std::move(loop));
}

static AudioScene *findScene(const std::string &name) {
    auto found = s_scenes.find(name);
    return found == s_scenes.end() ? nullptr : &found->second;
}

bool Audio::initialize() {
    ma_engine_config config = ma_engine_config_init();
    config.listenerCount = MA_ENGINE_MAX_LISTENERS;
    s_engine = std::make_unique<ma_engine>();
    if (ma_engine_init(&config, s_engine.get()) != MA_SUCCESS) {
        LOG_ERROR("audio device not ready, running without sound");
        s_engine.reset();
        return false;
    }
    return true;
}

void Audio::shutdown() {
    for (auto &[name, audioScene] : s_scenes) {
        for (AudioLoop &loop : audioScene.loops) {
            ma_sound_uninit(loop.sound.get());
        }
        for (auto &state : audioScene.states) {
            ma_sound_group_uninit(state.get());
        }
        ma_sound_group_uninit(audioScene.bus.get());
    }
    for (auto &[name, effect] : s_effects) {
        for (auto &voice : effect.voices) {
            ma_sound_uninit(voice.get());
        }
    }
    s_scenes.clear();
    s_effects.clear();
    if (s_engine != nullptr) {
        ma_engine_uninit(s_engine.get());
        s_engine.reset();
    }
}

void Audio::loadSound(const std::string &sceneName, const AudioData &data, const Scene &scene) {
    if (s_engine == nullptr || s_scenes.contains(sceneName)) {
        return;
    }
    if (s_scenes.size() >= MA_ENGINE_MAX_LISTENERS) {
        LOG_ERROR("audio " << sceneName << ": too many scenes");
        return;
    }
    std::unique_ptr<ma_sound_group> bus = createBus(nullptr);
    if (bus == nullptr) {
        LOG_ERROR("audio " << sceneName << ": failed to create bus");
        return;
    }
    for (const auto &[name, source] : data.effects) {
        loadEffect(name, source);
    }
    AudioScene &added = s_scenes[sceneName];
    added.listener = static_cast<ma_uint32>(s_scenes.size() - 1);
    added.bus = std::move(bus);
    for (const auto &[name, source] : data.loops) {
        loadLoop(added, name, source, scene);
    }
    LOG_INFO("audio " << sceneName << ": " << added.loops.size() << " loops, " << data.effects.size() << " effects");
}

void Audio::play(const std::string &effect) {
    auto found = s_effects.find(effect);
    if (found == s_effects.end()) {
        return;
    }
    AudioEffect &sound = found->second;
    ma_sound *voice = sound.voices[sound.next].get();
    sound.next = (sound.next + 1) % sound.voices.size();
    ma_sound_seek_to_pcm_frame(voice, 0);
    ma_sound_start(voice);
    sound.playedAt = ma_engine_get_time_in_milliseconds(s_engine.get());
}

void Audio::setListener(const std::string &sceneName, const Camera &camera) {
    AudioScene *found = findScene(sceneName);
    if (found == nullptr) {
        return;
    }
    const CameraPose &pose = camera.getPose();
    ma_engine_listener_set_position(s_engine.get(), found->listener, pose.position.x, pose.position.y, pose.position.z);
    ma_engine_listener_set_direction(s_engine.get(), found->listener, pose.look.x, pose.look.y, pose.look.z);
    ma_engine_listener_set_world_up(s_engine.get(), found->listener, pose.up.x, pose.up.y, pose.up.z);
}

void Audio::fadeSound(const std::string &sceneName, float volume, float seconds) {
    AudioScene *found = findScene(sceneName);
    if (found == nullptr) {
        return;
    }
    ma_uint64 length = toMilliseconds(seconds);
    if (volume <= Silence) {
        ma_uint64 stopTime = ma_engine_get_time_in_milliseconds(s_engine.get()) + length;
        for (AudioLoop &loop : found->loops) {
            ma_sound_set_stop_time_in_milliseconds(loop.sound.get(), stopTime);
        }
    } else {
        bool isSilent = ma_sound_group_get_current_fade_volume(found->bus.get()) <= Silence;
        for (AudioLoop &loop : found->loops) {
            ma_sound_set_stop_time_in_pcm_frames(loop.sound.get(), NoStopTime);
            if (isSilent) {
                ma_sound_seek_to_pcm_frame(loop.sound.get(), 0);
            }
            ma_sound_start(loop.sound.get());
        }
    }
    ma_sound_group_set_fade_in_milliseconds(found->bus.get(), -1.0f, volume, length);
}

void Audio::setState(const std::string &sceneName, const std::string &stateName, float seconds) {
    AudioScene *found = findScene(sceneName);
    if (found == nullptr) {
        return;
    }
    ma_uint64 length = toMilliseconds(seconds);
    for (size_t i = 0; i < found->states.size(); i++) {
        float volume = found->stateNames[i] == stateName ? 1.0f : 0.0f;
        ma_sound_group_set_fade_in_milliseconds(found->states[i].get(), -1.0f, volume, length);
    }
}

AudioDebugInfo Audio::getDebugInfo(const std::string &sceneName) {
    AudioDebugInfo info;
    AudioScene *found = findScene(sceneName);
    if (found == nullptr) {
        return info;
    }
    info.fade = ma_sound_group_get_current_fade_volume(found->bus.get());
    for (size_t i = 0; i < found->states.size(); i++) {
        info.states.push_back({found->stateNames[i], ma_sound_group_get_current_fade_volume(found->states[i].get())});
    }
    ma_vec3f listener = ma_engine_listener_get_position(s_engine.get(), found->listener);
    for (AudioLoop &loop : found->loops) {
        AudioLoopInfo loopInfo;
        loopInfo.name = loop.name;
        loopInfo.isPlaying = ma_sound_is_playing(loop.sound.get());
        loopInfo.volume = ma_sound_get_volume(loop.sound.get());
        float gain = loopInfo.volume * info.fade;
        if (loop.state >= 0) {
            gain *= info.states[loop.state].fade;
        }
        if (loop.position.has_value()) {
            float distance = glm::length(*loop.position - glm::vec3(listener.x, listener.y, listener.z));
            loopInfo.distance = distance;
            gain *= getAttenuation(loop, distance);
        }
        loopInfo.gain = loopInfo.isPlaying ? gain : 0.0f;
        info.loops.push_back(loopInfo);
    }
    ma_uint64 now = ma_engine_get_time_in_milliseconds(s_engine.get());
    for (const auto &[name, effect] : s_effects) {
        float sincePlayed = std::numeric_limits<float>::infinity();
        if (effect.playedAt.has_value()) {
            sincePlayed = static_cast<float>(now - *effect.playedAt) / 1000.0f;
        }
        info.effects.push_back({name, sincePlayed});
    }
    return info;
}

void Audio::setLoopVolume(const std::string &sceneName, const std::string &loop, float volume) {
    AudioScene *found = findScene(sceneName);
    if (found == nullptr) {
        return;
    }
    for (AudioLoop &candidate : found->loops) {
        if (candidate.name == loop) {
            ma_sound_set_volume(candidate.sound.get(), volume);
            return;
        }
    }
}
