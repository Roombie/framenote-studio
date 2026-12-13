#include "ui/TimelinePanel.h"
#include "application/EditorCommand.h"
#include "ui/Theme.h"
#include "core/Thumbnail.h"
#include <algorithm>
#include <string>
#include <utility>
#include <imgui.h>

namespace Framenote {

TimelinePanel::TimelinePanel(DocumentTab* tab, ToolIcons* icons,
                             std::function<void()> beforeChange, float thumbSize)
    : m_tab(tab), m_document(tab->document.get()), m_timeline(tab->timeline.get()),
      m_history(tab->history.get()), m_icons(icons), m_beforeChange(std::move(beforeChange)),
      m_thumbSize(std::clamp(thumbSize, 24.0f, 128.0f))
{}

void TimelinePanel::prepareChange() {
    if (m_beforeChange) m_beforeChange();
    m_timeline->pause();
}

void TimelinePanel::pushFullHistory() {
    prepareChange();
    if (m_history) m_history->push(History::captureDocument(*m_document, m_timeline->currentFrame()));
}

bool TimelinePanel::iconButton(const char* id, SDL_Texture* icon,
                               const char* fallback, ImVec2 size,
                               const char* tooltip) {
    bool clicked = false;
    if (icon) {
        ImTextureID tid = (ImTextureID)(intptr_t)icon;
        ImVec4 tint = (Theme::current() == ThemeMode::Light)
            ? ImVec4(0.15f, 0.15f, 0.15f, 1.0f)
            : ImVec4(1.0f,  1.0f,  1.0f,  1.0f);
        clicked = ImGui::ImageButton(id, tid, size, {0,0}, {1,1}, {0,0,0,0}, tint);
    } else {
        clicked = ImGui::Button(fallback, size);
    }
    if (tooltip && ImGui::IsItemHovered())
        ImGui::SetTooltip("%s", tooltip);
    return clicked;
}

void TimelinePanel::render(bool* open) {
    if (!ImGui::Begin("Timeline", open, ImGuiWindowFlags_NoScrollbar)) {
        ImGui::End();
        return;
    }

    renderPlaybackControls();
    ImGui::Separator();
    renderFrameStrip();

    ImGui::End();
}

void TimelinePanel::renderPlaybackControls() {
    ImVec2 btnSize = {28, 28};
    bool   playing = m_timeline->isPlaying();
    int    current = m_timeline->currentFrame();
    int    total   = m_timeline->frameCount();

    // |< First frame — auto-pauses if playing
    ImGui::BeginDisabled(current == 0 && !playing);
    if (iconButton("##first", m_icons ? m_icons->firstFrame : nullptr,
                   "|<", btnSize, "First frame  (Shift+Left)")) {
        prepareChange();
        m_timeline->setCurrentFrame(0);
    }
    ImGui::EndDisabled();

    ImGui::SameLine();

    // < Previous frame — auto-pauses if playing
    ImGui::BeginDisabled(current == 0 && !playing);
    if (iconButton("##prev", m_icons ? m_icons->prevFrame : nullptr,
                   "<", btnSize, "Previous frame  (Left arrow)")) {
        prepareChange();
        m_timeline->prevFrame();
    }
    ImGui::EndDisabled();

    ImGui::SameLine();

    // Play / Pause toggle
    if (playing) {
        if (iconButton("##pause", m_icons ? m_icons->pause : nullptr,
                       "||", btnSize, "Pause  (Enter)"))
            m_timeline->pause();
    } else {
        if (iconButton("##play", m_icons ? m_icons->play : nullptr,
                       ">", btnSize, "Play  (Enter)")) {
            prepareChange();
            m_timeline->play();
        }
    }

    ImGui::SameLine();

    // > Next frame — auto-pauses if playing
    ImGui::BeginDisabled(current == total - 1 && !playing);
    if (iconButton("##next", m_icons ? m_icons->nextFrame : nullptr,
                   ">", btnSize, "Next frame  (Right arrow)")) {
        prepareChange();
        m_timeline->nextFrame();
    }
    ImGui::EndDisabled();

    ImGui::SameLine();

    // >| Last frame — auto-pauses if playing
    ImGui::BeginDisabled(current == total - 1 && !playing);
    if (iconButton("##last", m_icons ? m_icons->lastFrame : nullptr,
                   ">|", btnSize, "Last frame  (Shift+Right)")) {
        prepareChange();
        m_timeline->setCurrentFrame(total - 1);
    }
    ImGui::EndDisabled();

    ImGui::SameLine();
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 8);

    // FPS slider
    ImGui::SetNextItemWidth(90.0f);
    int fps = m_timeline->fps();
    if (ImGui::SliderInt("FPS", &fps, 1, 60)) {
        m_timeline->setFps(fps);
        m_document->setFps(m_timeline->fps());
    }
    ImGui::SameLine();

    // Playback mode
    static const char* modeLabels[] = {"Once", "Loop", "Ping-Pong"};
    int mode = static_cast<int>(m_timeline->playbackMode());
    ImGui::SetNextItemWidth(92.0f);
    if (ImGui::Combo("##playback-mode", &mode, modeLabels, 3)) {
        m_timeline->setPlaybackMode(static_cast<PlaybackMode>(mode));
        m_document->setPlaybackMode(static_cast<PlaybackMode>(mode));
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Playback mode");

    ImGui::SameLine();

    // Onion skin
    bool onion = m_timeline->onionSkinEnabled();
    if (ImGui::Checkbox("Onion", &onion))
        m_timeline->setOnionSkin(onion);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Show the previous frame as a blue ghost");

    ImGui::SameLine();
    bool onionNext = m_timeline->onionSkinNextEnabled();
    if (ImGui::Checkbox("Next", &onionNext))
        m_timeline->setOnionSkinNext(onionNext);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Also show the next frame as a red ghost");

    ImGui::SameLine();
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 8);

    long long totalTicks = 0;
    for (int i = 0; i < m_document->frameCount(); ++i) totalTicks += m_document->frameHold(i);
    const double seconds = static_cast<double>(totalTicks) / std::max(1, m_timeline->fps());
    const int hold = m_document->frameHold(std::clamp(current, 0, m_document->frameCount() - 1));
    if (hold > 1)
        ImGui::TextDisabled("%d / %d  (hold x%d)  %.2f s", current + 1, total, hold, seconds);
    else
        ImGui::TextDisabled("%d / %d  %.2f s", current + 1, total, seconds);

    if (m_timeline->hasLoopRange()) {
        ImGui::SameLine();
        ImGui::TextDisabled("| loop %d-%d", m_timeline->loopStart() + 1, m_timeline->loopEnd() + 1);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Playback loops inside this range. Right-click a frame to change it.");
    }
}

void TimelinePanel::renderFrameStrip() {
    const float thumb = m_thumbSize;
    ImGui::BeginChild("##FrameStrip", ImVec2(0, thumb + 36), false,
                      ImGuiWindowFlags_HorizontalScrollbar);
    const int count = m_document->frameCount();
    const int current = m_timeline->currentFrame();
    const bool editable = m_document->activeLayerEditable();
    enum class Action { None, Select, Add, InsertBefore, InsertAfter, Duplicate, Delete, Left, Right,
                        MoveTo, SetHold, LoopStart, LoopEnd, ClearLoop, ClearCel };
    Action action = Action::None;
    int actionIndex = -1;
    int actionValue = 0;
    const int size = static_cast<int>(thumb);
    const bool light = Theme::current() == ThemeMode::Light;
    const ImU32 checkerA = light ? IM_COL32(225, 225, 225, 255) : IM_COL32(67, 67, 73, 255);
    const ImU32 checkerB = light ? IM_COL32(192, 192, 192, 255) : IM_COL32(47, 47, 53, 255);
    const ImU32 accent = IM_COL32(43, 184, 214, 255);
    const bool hasRange = m_timeline->hasLoopRange();

    for (int i = 0; i < count; ++i) {
        ImGui::PushID(i);
        const ImVec2 origin = ImGui::GetCursorScreenPos();
        if (ImGui::InvisibleButton("##frame", ImVec2(thumb, thumb + 22))) {
            action = Action::Select;
            actionIndex = i;
        }
        const bool hovered = ImGui::IsItemHovered();

        if (ImGui::BeginDragDropSource()) {
            ImGui::SetDragDropPayload("FRAMENOTE_FRAME", &i, sizeof(int));
            ImGui::Text("Move frame %d", i + 1);
            ImGui::EndDragDropSource();
        }
        if (ImGui::BeginDragDropTarget()) {
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("FRAMENOTE_FRAME")) {
                const int from = *static_cast<const int*>(payload->Data);
                if (from != i) { action = Action::MoveTo; actionIndex = from; actionValue = i; }
            }
            ImGui::EndDragDropTarget();
        }

        if (ImGui::IsRectVisible(origin, {origin.x + thumb, origin.y + thumb})) {
            auto* draw = ImGui::GetWindowDrawList();
            for (int y = 0; y < size; y += 6)
                for (int x = 0; x < size; x += 6)
                    draw->AddRectFilled({origin.x + x, origin.y + y},
                        {origin.x + std::min(size, x + 6), origin.y + std::min(size, y + 6)},
                        ((x / 6 + y / 6) % 2) ? checkerA : checkerB);

            // Sample only visible cells of the layer composite; merge horizontal
            // color runs. No per-frame GPU textures or cache invalidation needed.
            const auto pixels = buildDocumentThumbnail(*m_document, i, size);
            for (int y = 0; y < size; ++y) {
                for (int x = 0; x < size;) {
                    const uint32_t argb = pixels[y * size + x];
                    int end = x + 1;
                    while (end < size && pixels[y * size + end] == argb) ++end;
                    if ((argb >> 24) != 0) {
                        const ImU32 color = IM_COL32((argb >> 16) & 255, (argb >> 8) & 255,
                                                    argb & 255, argb >> 24);
                        draw->AddRectFilled({origin.x + x, origin.y + y}, {origin.x + end, origin.y + y + 1}, color);
                    }
                    x = end;
                }
            }
            const bool inRange = hasRange && i >= m_timeline->loopStart() && i <= m_timeline->loopEnd();
            const ImU32 border = i == current ? accent :
                (hovered ? IM_COL32(165, 165, 180, 255) : IM_COL32(100, 100, 115, 255));
            draw->AddRect(origin, {origin.x + thumb, origin.y + thumb}, border, 0, 0, i == current ? 2.0f : 1.0f);

            const std::string label = std::to_string(i + 1);
            draw->AddText({origin.x + (thumb - ImGui::CalcTextSize(label.c_str()).x) / 2,
                           origin.y + thumb + 2}, ImGui::GetColorU32(ImGuiCol_Text), label.c_str());

            const int hold = m_document->frameHold(i);
            if (hold > 1) {
                const std::string badge = "x" + std::to_string(hold);
                const ImVec2 textSize = ImGui::CalcTextSize(badge.c_str());
                const ImVec2 p0 = {origin.x + thumb - textSize.x - 4.0f, origin.y + 1.0f};
                draw->AddRectFilled(p0, {p0.x + textSize.x + 3.0f, p0.y + textSize.y + 1.0f}, IM_COL32(0, 0, 0, 170), 2.0f);
                draw->AddText({p0.x + 1.5f, p0.y}, IM_COL32(255, 230, 120, 255), badge.c_str());
            }

            if (inRange) {
                const float y = origin.y + thumb + 18.0f;
                draw->AddRectFilled({origin.x, y}, {origin.x + thumb, y + 3.0f}, accent);
            }
        }

        if (hovered) {
            const int hold = m_document->frameHold(i);
            if (hold > 1)
                ImGui::SetTooltip("Frame %d (hold x%d) - drag to reorder, right-click for actions", i + 1, hold);
            else
                ImGui::SetTooltip("Frame %d - drag to reorder, right-click for actions", i + 1);
        }

        if (ImGui::BeginPopupContextItem("##FrameCtx")) {
            auto choose = [&](const char* text, Action selected, bool enabled = true) {
                if (ImGui::MenuItem(text, nullptr, false, enabled)) { action = selected; actionIndex = i; }
            };
            choose("Insert Frame Before", Action::InsertBefore);
            choose("Insert Frame After", Action::InsertAfter);
            choose("Duplicate", Action::Duplicate);
            choose("Delete", Action::Delete, count > 1);
            ImGui::Separator();
            choose("Move Left", Action::Left, i > 0);
            choose("Move Right", Action::Right, i + 1 < count);
            ImGui::Separator();
            {
                int hold = m_tab->pendingHoldValue > 0 ? m_tab->pendingHoldValue : m_document->frameHold(i);
                ImGui::SetNextItemWidth(140.0f);
                if (ImGui::SliderInt("Hold", &hold, 1, Document::MAX_HOLD, "x%d", ImGuiSliderFlags_AlwaysClamp))
                    m_tab->pendingHoldValue = hold;
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("How many ticks (1/FPS) this frame stays on screen");
                if (ImGui::IsItemDeactivatedAfterEdit() && m_tab->pendingHoldValue > 0) {
                    action = Action::SetHold;
                    actionIndex = i;
                    actionValue = m_tab->pendingHoldValue;
                    m_tab->pendingHoldValue = -1;
                }
            }
            ImGui::Separator();
            choose("Set Loop Start Here", Action::LoopStart);
            choose("Set Loop End Here", Action::LoopEnd);
            choose("Clear Loop Range", Action::ClearLoop, hasRange);
            ImGui::Separator();
            choose("Clear Frame (active layer)", Action::ClearCel, editable);
            ImGui::EndPopup();
        }
        else if (m_tab->pendingHoldValue > 0 && i == count - 1) {
            // Popup closed without releasing the slider: drop the pending value.
            m_tab->pendingHoldValue = -1;
        }

        if (i == current && m_tab->timelineScrolledFrame != current) {
            ImGui::SetScrollHereX(0.5f);
            m_tab->timelineScrolledFrame = current;
        }

        ImGui::SameLine();
        ImGui::PopID();
    }
    if (ImGui::Button("+##AddFrame", ImVec2(thumb, thumb))) action = Action::Add;
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Add frame at the end");
    ImGui::EndChild();

    // Mutate after rendering the strip, never during iteration over its old count.
    if (action == Action::None) return;

    switch (action) {
    case Action::Select:
        prepareChange();
        m_timeline->setCurrentFrame(actionIndex);
        return;
    case Action::LoopStart: {
        const int end = hasRange ? std::max(m_timeline->loopEnd(), actionIndex) : count - 1;
        m_timeline->setLoopRange(actionIndex, end);
        m_document->setLoopRange(actionIndex, end);
        return;
    }
    case Action::LoopEnd: {
        const int start = hasRange ? std::min(m_timeline->loopStart(), actionIndex) : 0;
        m_timeline->setLoopRange(start, actionIndex);
        m_document->setLoopRange(start, actionIndex);
        return;
    }
    case Action::ClearLoop:
        m_timeline->clearLoopRange();
        m_document->clearLoopRange();
        return;
    case Action::ClearCel:
        prepareChange();
        if (m_history) m_history->push(History::captureCel(*m_document, actionIndex));
        m_document->frame(actionIndex).clear();
        m_document->markDirty();
        return;
    case Action::SetHold:
        prepareChange();
        EditorCommandExecutor::execute(*m_document, *m_history, current,
                                       SetFrameHold{actionIndex, actionValue});
        return;
    default:
        break;
    }

    prepareChange();
    int focus = current;
    switch (action) {
    case Action::Add: focus = EditorCommandExecutor::execute(*m_document,*m_history,current,AddFrame{}).focusedFrame; break;
    case Action::InsertBefore: focus = EditorCommandExecutor::execute(*m_document,*m_history,current,AddFrame{actionIndex}).focusedFrame; break;
    case Action::InsertAfter: focus = EditorCommandExecutor::execute(*m_document,*m_history,current,AddFrame{actionIndex+1}).focusedFrame; break;
    case Action::Duplicate: focus = EditorCommandExecutor::execute(*m_document,*m_history,current,DuplicateFrame{actionIndex}).focusedFrame; break;
    case Action::Delete: focus = EditorCommandExecutor::execute(*m_document,*m_history,current,DeleteFrame{actionIndex}).focusedFrame; break;
    case Action::Left: focus = EditorCommandExecutor::execute(*m_document,*m_history,current,MoveFrame{actionIndex,actionIndex-1}).focusedFrame; break;
    case Action::Right: focus = EditorCommandExecutor::execute(*m_document,*m_history,current,MoveFrame{actionIndex,actionIndex+1}).focusedFrame; break;
    case Action::MoveTo: focus = EditorCommandExecutor::execute(*m_document,*m_history,current,MoveFrame{actionIndex,actionValue}).focusedFrame; break;
    default: break;
    }
    m_tab->syncTimelineWithDocument();
    m_timeline->setCurrentFrame(focus);
}

} // namespace Framenote
