#include "postprocessingpanel.h"

#include "debug/debugcontext.h"
#include "render/postprocess/depthviewpass.h"
#include "render/postprocess/fogpass.h"
#include "render/postprocess/kuwaharapass.h"
#include "render/postprocess/shadowviewpass.h"
#include "render/scenerenderer.h"

#include <imgui.h>

#include <memory>
#include <string>
#include <vector>

namespace PostProcessingPanel {

static void drawKuwahara(KuwaharaPass &kuwahara) {
    KuwaharaSettings settings = kuwahara.getSettings();
    ImGui::Indent();
    ImGui::SliderFloat("Radius", &settings.radius, 1.0f, 24.0f, "%.1f");
    ImGui::SliderFloat("Sharpness", &settings.sharpness, 1.0f, 16.0f, "%.1f");
    ImGui::SliderFloat("Smoothing", &settings.smoothing, 0.0f, 6.0f, "%.1f");
    ImGui::SliderFloat("Alignment", &settings.alignment, 0.0f, 2.0f, "%.2f");
    ImGui::SliderInt("Scale", &settings.scale, 1, 4);
    ImGui::Unindent();
    kuwahara.setSettings(settings);
}

static void drawDepthView(DepthViewPass &depthView) {
    DepthViewSettings settings = depthView.getSettings();
    ImGui::Indent();
    ImGui::Combo("Mode", &settings.mode, "raw depth\0depth in meters\0");
    ImGui::SliderFloat("Range (m)", &settings.range, 0.5f, 100.0f, "%.1f");
    ImGui::Unindent();
    depthView.setSettings(settings);
}

static void drawFog(FogPass &fog) {
    FogSettings settings = fog.getSettings();
    ImGui::Indent();
    ImGui::Combo("Mode", &settings.mode, "linear\0exponential\0exponential squared\0exponential with height\0");
    ImGui::ColorEdit3("Color", &settings.color.x);
    ImGui::SliderFloat("Density", &settings.density, 0.0f, 0.2f, "%.4f");
    ImGui::SliderFloat("Start", &settings.start, 0.0f, 500.0f, "%.1f");
    ImGui::SliderFloat("End", &settings.end, 0.0f, 1000.0f, "%.1f");
    ImGui::SliderFloat("Falloff", &settings.falloff, 0.0f, 1.0f, "%.3f");
    ImGui::SliderFloat("Base height", &settings.baseHeight, -50.0f, 50.0f, "%.1f");
    ImGui::Unindent();
    fog.setSettings(settings);
}

static void drawShadowView(ShadowViewPass &shadowView) {
    int layer = shadowView.getLayer();
    ImGui::Indent();
    ImGui::SliderInt("Layer", &layer, 0, ShadowPass::MaxViews - 1);
    ImGui::Unindent();
    shadowView.setLayer(layer);
}

void draw(DebugContext &context) {
    PostProcessor &postProcessor = context.sceneRenderer.getPostProcessor();
    const std::vector<std::unique_ptr<Pass>> &passes = postProcessor.getPasses();
    std::string title = "Post processing (" + std::to_string(passes.size()) + ")###PostProcessing";
    if (!ImGui::CollapsingHeader(title.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) {
        return;
    }

    int from = -1;
    int to = -1;
    for (int i = 0; i < static_cast<int>(passes.size()); i++) {
        Pass &pass = *passes[i];
        ImGui::PushID(i);
        if (ImGui::ArrowButton("up", ImGuiDir_Up)) {
            from = i;
            to = i - 1;
        }
        ImGui::SameLine();
        if (ImGui::ArrowButton("down", ImGuiDir_Down)) {
            from = i;
            to = i + 1;
        }
        ImGui::SameLine();
        ImGui::Checkbox(pass.name.c_str(), &pass.isEnabled);
        KuwaharaPass *kuwahara = dynamic_cast<KuwaharaPass *>(&pass);
        if (kuwahara != nullptr && pass.isEnabled) {
            drawKuwahara(*kuwahara);
        }
        DepthViewPass *depthView = dynamic_cast<DepthViewPass *>(&pass);
        if (depthView != nullptr && pass.isEnabled) {
            drawDepthView(*depthView);
        }
        FogPass *fog = dynamic_cast<FogPass *>(&pass);
        if (fog != nullptr && pass.isEnabled) {
            drawFog(*fog);
        }
        ShadowViewPass *shadowView = dynamic_cast<ShadowViewPass *>(&pass);
        if (shadowView != nullptr && pass.isEnabled) {
            drawShadowView(*shadowView);
        }
        ImGui::PopID();
    }
    postProcessor.movePass(from, to);
}

}
