#include "audiopanel.h"

#include "audio/audio.h"
#include "debug/debugcontext.h"
#include "screen/screen.h"

#include <imgui.h>

#include <cmath>
#include <cstdio>
#include <map>
#include <string>

static const float VolumeTolerance = 0.001f;
static const float FlashTime = 0.4f;
static const float NameWidth = 110.0f;
static const float DistanceWidth = 44.0f;
static const ImVec4 FlashColor = ImVec4(0.9f, 0.6f, 0.2f, 1.0f);

static std::map<std::string, std::map<std::string, float>> s_saved;

static std::map<std::string, float> &getSaved(const std::string &sceneName, const AudioDebugInfo &info) {
    auto found = s_saved.find(sceneName);
    if (found != s_saved.end()) {
        return found->second;
    }
    std::map<std::string, float> &saved = s_saved[sceneName];
    for (const AudioLoopInfo &loop : info.loops) {
        saved[loop.name] = loop.volume;
    }
    return saved;
}

static std::map<std::string, float> getChanged(const AudioDebugInfo &info, const std::map<std::string, float> &saved) {
    std::map<std::string, float> changed;
    for (const AudioLoopInfo &loop : info.loops) {
        auto found = saved.find(loop.name);
        if (found != saved.end() && std::abs(found->second - loop.volume) > VolumeTolerance) {
            changed[loop.name] = loop.volume;
        }
    }
    return changed;
}

static std::string formatValue(float value) {
    char buffer[16];
    std::snprintf(buffer, sizeof(buffer), "%.2f", value);
    return buffer;
}

static void drawMeter(const char *label, float value) {
    ImGui::Text("%s", label);
    ImGui::SameLine(NameWidth);
    ImGui::ProgressBar(value, ImVec2(-1.0f, 0.0f), formatValue(value).c_str());
}

static void drawLoops(const std::string &sceneName, const AudioDebugInfo &info, const std::map<std::string, float> &saved) {
    if (!ImGui::BeginTable("loops", 4, ImGuiTableFlags_SizingStretchProp)) {
        return;
    }
    ImGui::TableSetupColumn("loop", ImGuiTableColumnFlags_WidthFixed, NameWidth);
    ImGui::TableSetupColumn("gain", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableSetupColumn("distance", ImGuiTableColumnFlags_WidthFixed, DistanceWidth);
    ImGui::TableSetupColumn("volume", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableHeadersRow();
    for (const AudioLoopInfo &loop : info.loops) {
        ImGui::PushID(loop.name.c_str());
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        auto found = saved.find(loop.name);
        bool isChanged = found != saved.end() && std::abs(found->second - loop.volume) > VolumeTolerance;
        ImGui::Text("%s %s%s", loop.isPlaying ? "o" : "-", loop.name.c_str(), isChanged ? " *" : "");
        ImGui::TableNextColumn();
        ImGui::ProgressBar(loop.gain, ImVec2(-1.0f, 0.0f), loop.isPlaying ? formatValue(loop.gain).c_str() : "stopped");
        ImGui::TableNextColumn();
        if (loop.distance.has_value()) {
            ImGui::Text("%.1fm", *loop.distance);
        } else {
            ImGui::TextDisabled("-");
        }
        ImGui::TableNextColumn();
        float volume = loop.volume;
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::SliderFloat("##volume", &volume, 0.0f, 1.0f, "%.2f")) {
            Audio::setLoopVolume(sceneName, loop.name, volume);
        }
        ImGui::PopID();
    }
    ImGui::EndTable();
}

static void drawReset(const std::string &sceneName, const AudioDebugInfo &info, const std::map<std::string, float> &saved) {
    std::map<std::string, float> changed = getChanged(info, saved);
    ImGui::BeginDisabled(changed.empty());
    std::string label = "Reset (" + std::to_string(changed.size()) + ")";
    if (ImGui::Button(label.c_str())) {
        for (const auto &[name, volume] : changed) {
            Audio::setLoopVolume(sceneName, name, saved.at(name));
        }
    }
    ImGui::EndDisabled();
}

static void drawEffects(const AudioDebugInfo &info) {
    float right = ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x;
    for (size_t i = 0; i < info.effects.size(); i++) {
        const AudioEffectInfo &effect = info.effects[i];
        if (i > 0) {
            float width = ImGui::CalcTextSize(effect.name.c_str()).x + ImGui::GetStyle().FramePadding.x * 2.0f;
            if (ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x + width < right) {
                ImGui::SameLine();
            }
        }
        bool isFlashing = effect.sincePlayed < FlashTime;
        if (isFlashing) {
            ImGui::PushStyleColor(ImGuiCol_Button, FlashColor);
        }
        if (ImGui::Button(effect.name.c_str())) {
            Audio::play(effect.name);
        }
        if (isFlashing) {
            ImGui::PopStyleColor();
        }
    }
}

namespace AudioPanel {

void draw(DebugContext &context) {
    Screen &screen = *context.screens[context.current];
    std::string title = "Audio (" + screen.getName() + ")###Audio";
    if (!ImGui::CollapsingHeader(title.c_str())) {
        return;
    }
    AudioDebugInfo info = Audio::getDebugInfo(screen.getName());
    std::map<std::string, float> &saved = getSaved(screen.getName(), info);

    drawMeter("scene", info.fade);
    for (const AudioStateInfo &state : info.states) {
        drawMeter(state.name.c_str(), state.fade);
    }
    ImGui::Spacing();
    drawLoops(screen.getName(), info, saved);
    drawReset(screen.getName(), info, saved);
    if (!info.effects.empty()) {
        ImGui::SeparatorText("effects");
        drawEffects(info);
    }
}

}
