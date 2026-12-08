#include "renderingpanel.h"

#include "debug/debugcontext.h"
#include "render/scenerenderer.h"

#include <imgui.h>

#include <string>

static const int Resolutions[] = {512, 1024, 2048, 4096};
static const char *ResolutionNames = "512\0" "1024\0" "2048\0" "4096\0";

static int getResolutionIndex(int resolution) {
    for (int i = 0; i < IM_ARRAYSIZE(Resolutions); i++) {
        if (Resolutions[i] == resolution) {
            return i;
        }
    }
    return 0;
}

static void drawShadows(ShadowPass &shadows) {
    int used = static_cast<int>(shadows.getViews().size());
    std::string title = "Shadows (" + std::to_string(used) + "/" + std::to_string(ShadowPass::MaxViews) + ")###Shadows";
    if (!ImGui::CollapsingHeader(title.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) {
        return;
    }

    ShadowSettings settings = shadows.getSettings();
    int resolution = getResolutionIndex(settings.resolution);
    ImGui::Checkbox("Enabled##shadows", &settings.isEnabled);
    ImGui::Combo("Resolution", &resolution, ResolutionNames);
    ImGui::SliderFloat("Normal offset (texels)", &settings.normalOffset, 0.0f, 10.0f, "%.1f");
    ImGui::SliderInt("Softness", &settings.softness, 0, 4);
    settings.resolution = Resolutions[resolution];
    shadows.setSettings(settings);
}

static void drawNormalMapping(NormalMapSettings &settings) {
    if (!ImGui::CollapsingHeader("Normal mapping", ImGuiTreeNodeFlags_DefaultOpen)) {
        return;
    }
    ImGui::Checkbox("Enabled##normalMapping", &settings.isEnabled);
    ImGui::SliderFloat("Strength", &settings.strength, 0.0f, 3.0f, "%.2f");
}

namespace RenderingPanel {

void draw(DebugContext &context) {
    drawShadows(context.sceneRenderer.getShadowPass());
    drawNormalMapping(context.sceneRenderer.getNormalMapSettings());
}

}
