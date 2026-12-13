#include "ui/PreviewPanel.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace Framenote {

void PreviewPanel::render(bool* open) {
    if (!ImGui::Begin("Preview", open, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
        ImGui::End();
        return;
    }

    m_tab->syncPreviewTimeline();
    Timeline& preview = *m_tab->previewTimeline;
    Document& doc = *m_tab->document;

    // ── Controls ─────────────────────────────────────────────────────────────
    if (preview.isPlaying()) {
        if (ImGui::SmallButton("Pause")) preview.pause();
    }
    else if (ImGui::SmallButton(" Play ")) {
        preview.play();
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Play the animation here while you keep editing");

    ImGui::SameLine();
    static const char* zoomLabels[] = {"Fit", "1x", "2x", "4x", "8x"};
    static const int   zoomValues[] = {0, 1, 2, 4, 8};
    int zoomIndex = 0;
    for (int i = 0; i < 5; ++i) if (zoomValues[i] == m_tab->previewZoomMode) zoomIndex = i;
    ImGui::SetNextItemWidth(52.0f);
    if (ImGui::Combo("##preview-zoom", &zoomIndex, zoomLabels, 5)) m_tab->previewZoomMode = zoomValues[zoomIndex];
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Preview zoom");

    ImGui::SameLine();
    static const char* speedLabels[] = {"0.25x", "0.5x", "1x", "2x"};
    static const float speedValues[] = {0.25f, 0.5f, 1.0f, 2.0f};
    int speedIndex = 2;
    for (int i = 0; i < 4; ++i) if (std::fabs(speedValues[i] - m_tab->previewSpeed) < 0.01f) speedIndex = i;
    ImGui::SetNextItemWidth(62.0f);
    if (ImGui::Combo("##preview-speed", &speedIndex, speedLabels, 4)) m_tab->previewSpeed = speedValues[speedIndex];
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Playback speed (preview only)");

    ImGui::SameLine();
    ImGui::Checkbox("Checker", &m_tab->previewChecker);

    // While paused, mirror the frame being edited.
    if (!preview.isPlaying())
        preview.setCurrentFrame(m_tab->timeline->currentFrame());

    const int frame = std::clamp(preview.currentFrame(), 0, doc.frameCount() - 1);
    ImGui::TextDisabled("Frame %d / %d", frame + 1, doc.frameCount());

    // ── Image ────────────────────────────────────────────────────────────────
    ImVec2 avail = ImGui::GetContentRegionAvail();
    if (avail.x < 8.0f || avail.y < 8.0f) {
        ImGui::End();
        return;
    }

    const int cw = doc.canvasSize().width;
    const int ch = doc.canvasSize().height;

    doc.composite(frame, m_tab->previewScratch);
    m_tab->renderer->uploadPreview(m_tab->previewScratch.data());

    float scale = 1.0f;
    if (m_tab->previewZoomMode <= 0) {
        scale = std::min(avail.x / static_cast<float>(cw), avail.y / static_cast<float>(ch));
        if (scale >= 1.0f) scale = std::floor(scale); // keep pixels crisp
        if (scale <= 0.0f) scale = 0.01f;
    }
    else {
        scale = static_cast<float>(m_tab->previewZoomMode);
    }

    const float drawW = cw * scale;
    const float drawH = ch * scale;
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const ImVec2 pos = {
        origin.x + std::max(0.0f, (avail.x - drawW) * 0.5f),
        origin.y + std::max(0.0f, (avail.y - drawH) * 0.5f)
    };
    const ImVec2 end = {pos.x + drawW, pos.y + drawH};

    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->PushClipRect(origin, {origin.x + avail.x, origin.y + avail.y}, true);
    if (m_tab->previewChecker)
        dl->AddImage((ImTextureID)(intptr_t)m_tab->renderer->checkerboardTexture(), pos, end);
    dl->AddImage((ImTextureID)(intptr_t)m_tab->renderer->previewTexture(), pos, end);
    dl->AddRect(pos, end, IM_COL32(80, 80, 80, 255));
    dl->PopClipRect();

    ImGui::Dummy(avail);
    ImGui::End();
}

} // namespace Framenote
