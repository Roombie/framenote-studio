#include "ui/LayersPanel.h"
#include "application/EditorCommand.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

namespace Framenote {

LayersPanel::LayersPanel(DocumentTab* tab, std::function<void()> beforeChange)
    : m_tab(tab), m_beforeChange(std::move(beforeChange))
{}

void LayersPanel::pushFullHistory() {
    if (m_beforeChange) m_beforeChange();
    m_tab->timeline->pause();
    m_tab->history->push(History::captureDocument(*m_tab->document,
                                                  m_tab->timeline->currentFrame()));
}

void LayersPanel::render(bool* open) {
    if (!ImGui::Begin("Layers", open)) {
        ImGui::End();
        return;
    }

    Document& doc = *m_tab->document;
    const int count = doc.layerCount();
    const int active = doc.activeLayer();
    const bool busy = m_tab->canvasStrokeActive || m_tab->ctrlDragActive;

    enum class Action { None, Add, Duplicate, Delete, Up, Down, MergeDown, Flatten, MoveTo, Select, Rename };
    Action action = Action::None;
    int index = -1;
    int value = 0;

    // ── Toolbar ──────────────────────────────────────────────────────────────
    ImGui::BeginDisabled(busy);

    auto toolButton = [&](const char* label, const char* tooltip, bool enabled, Action a) {
        ImGui::BeginDisabled(!enabled);
        if (ImGui::SmallButton(label)) { action = a; index = active; }
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("%s", tooltip);
        ImGui::SameLine();
    };

    toolButton("+",     "New layer above the active layer (Shift+N)", true,              Action::Add);
    toolButton("Dup",   "Duplicate active layer",                      true,              Action::Duplicate);
    toolButton("Del",   "Delete active layer",                         count > 1,         Action::Delete);
    toolButton("Up",    "Move active layer up",                        active + 1 < count, Action::Up);
    toolButton("Down",  "Move active layer down",                      active > 0,        Action::Down);
    toolButton("Merge", "Merge active layer into the layer below (Ctrl+E)", active > 0,   Action::MergeDown);
    ImGui::NewLine();

    // ── Active layer opacity ─────────────────────────────────────────────────
    {
        Layer& info = doc.layer(active);
        int percent = static_cast<int>(std::lround(info.opacity * 100.0 / 255.0));
        ImGui::SetNextItemWidth(std::max(80.0f, ImGui::GetContentRegionAvail().x - 8.0f));
        if (ImGui::SliderInt("##layer-opacity", &percent, 0, 100, "Opacity %d%%", ImGuiSliderFlags_AlwaysClamp)) {
            info.opacity = static_cast<uint8_t>(std::lround(percent * 255.0 / 100.0));
            doc.markDirty();
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Opacity of '%s'", info.name.c_str());
    }

    ImGui::Separator();

    // ── Layer list (top layer first) ─────────────────────────────────────────
    ImGui::BeginChild("##layer-list", ImVec2(0, 0), false);

    for (int l = count - 1; l >= 0; --l) {
        ImGui::PushID(l);
        Layer& info = doc.layer(l);
        const bool isActive = l == active;

        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(3.0f, 1.0f));
        if (ImGui::SmallButton(info.visible ? "[o]" : "[  ]")) {
            if (m_beforeChange) m_beforeChange();
            EditorCommandExecutor::execute(doc, *m_tab->history,
                m_tab->timeline->currentFrame(), SetLayerVisibility{l, !info.visible});
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip(info.visible ? "Visible (click to hide)" : "Hidden (click to show)");
        ImGui::SameLine(0.0f, 2.0f);
        if (ImGui::SmallButton(info.locked ? "[#]" : "[  ]")) {
            if (m_beforeChange) m_beforeChange();
            EditorCommandExecutor::execute(doc, *m_tab->history,
                m_tab->timeline->currentFrame(), SetLayerLocked{l, !info.locked});
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip(info.locked ? "Locked (click to unlock)" : "Unlocked (click to lock)");
        ImGui::PopStyleVar();
        ImGui::SameLine();

        if (m_tab->layerRenameIndex == l) {
            if (m_tab->layerRenameFocus) {
                ImGui::SetKeyboardFocusHere();
                m_tab->layerRenameFocus = false;
            }
            ImGui::SetNextItemWidth(-1.0f);
            const bool entered = ImGui::InputText(
                "##rename", m_tab->layerRenameBuffer, sizeof(m_tab->layerRenameBuffer),
                ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
            const bool cancelled = ImGui::IsKeyPressed(ImGuiKey_Escape, false);
            if (cancelled) {
                m_tab->layerRenameIndex = -1;
            }
            else if (entered || ImGui::IsItemDeactivated()) {
                action = Action::Rename;
                index = l;
            }
        }
        else {
            std::string label = info.name;
            if (!info.visible) label += "  (hidden)";
            if (info.locked)   label += "  (locked)";
            label += "##layer-row";

            if (ImGui::Selectable(label.c_str(), isActive, ImGuiSelectableFlags_AllowDoubleClick)) {
                action = Action::Select;
                index = l;
                if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                    m_tab->layerRenameIndex = l;
                    m_tab->layerRenameFocus = true;
                    std::strncpy(m_tab->layerRenameBuffer, info.name.c_str(), sizeof(m_tab->layerRenameBuffer) - 1);
                    m_tab->layerRenameBuffer[sizeof(m_tab->layerRenameBuffer) - 1] = '\0';
                }
            }

            if (!busy && ImGui::BeginDragDropSource()) {
                ImGui::SetDragDropPayload("FRAMENOTE_LAYER", &l, sizeof(int));
                ImGui::Text("Move '%s'", info.name.c_str());
                ImGui::EndDragDropSource();
            }

            if (ImGui::BeginDragDropTarget()) {
                if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("FRAMENOTE_LAYER")) {
                    const int from = *static_cast<const int*>(payload->Data);
                    if (from != l) { action = Action::MoveTo; index = from; value = l; }
                }
                ImGui::EndDragDropTarget();
            }

            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("%s\nOpacity %d%%\nDouble-click to rename, drag to reorder, right-click for actions",
                                  info.name.c_str(), static_cast<int>(std::lround(info.opacity * 100.0 / 255.0)));
            }

            if (ImGui::BeginPopupContextItem("##layer-menu")) {
                auto choose = [&](const char* text, Action a, bool enabled = true) {
                    if (ImGui::MenuItem(text, nullptr, false, enabled && !busy)) { action = a; index = l; }
                };
                if (ImGui::MenuItem("Rename")) {
                    m_tab->layerRenameIndex = l;
                    m_tab->layerRenameFocus = true;
                    std::strncpy(m_tab->layerRenameBuffer, info.name.c_str(), sizeof(m_tab->layerRenameBuffer) - 1);
                    m_tab->layerRenameBuffer[sizeof(m_tab->layerRenameBuffer) - 1] = '\0';
                }
                choose("Duplicate", Action::Duplicate);
                choose("Delete", Action::Delete, count > 1);
                ImGui::Separator();
                choose("Move Up", Action::Up, l + 1 < count);
                choose("Move Down", Action::Down, l > 0);
                ImGui::Separator();
                choose("Merge Down", Action::MergeDown, l > 0);
                choose("Flatten Visible Layers", Action::Flatten, count > 1);
                ImGui::EndPopup();
            }
        }

        ImGui::PopID();
    }

    ImGui::EndChild();
    ImGui::EndDisabled();
    ImGui::End();

    // ── Apply after rendering so the list never mutates mid-iteration ────────
    if (action == Action::None || index < 0 || index >= doc.layerCount())
        return;

    switch (action) {
    case Action::Select:
        doc.setActiveLayer(index);
        break;
    case Action::Rename: {
        std::string name = m_tab->layerRenameBuffer;
        m_tab->layerRenameIndex = -1;
        if (m_beforeChange) m_beforeChange();
        EditorCommandExecutor::execute(doc, *m_tab->history,
            m_tab->timeline->currentFrame(), RenameLayer{index, std::move(name)});
        break;
    }
    case Action::Add:
        if (m_beforeChange) m_beforeChange();
        EditorCommandExecutor::execute(doc, *m_tab->history,
            m_tab->timeline->currentFrame(), AddLayer{"", index + 1});
        break;
    case Action::Duplicate:
        if (m_beforeChange) m_beforeChange();
        EditorCommandExecutor::execute(doc, *m_tab->history,
            m_tab->timeline->currentFrame(), DuplicateLayer{index});
        break;
    case Action::Delete:
        if (m_beforeChange) m_beforeChange();
        EditorCommandExecutor::execute(doc, *m_tab->history,
            m_tab->timeline->currentFrame(), DeleteLayer{index});
        break;
    case Action::Up:
        if (m_beforeChange) m_beforeChange();
        EditorCommandExecutor::execute(doc, *m_tab->history,
            m_tab->timeline->currentFrame(), MoveLayer{index, index + 1});
        break;
    case Action::Down:
        if (m_beforeChange) m_beforeChange();
        EditorCommandExecutor::execute(doc, *m_tab->history,
            m_tab->timeline->currentFrame(), MoveLayer{index, index - 1});
        break;
    case Action::MoveTo:
        if (m_beforeChange) m_beforeChange();
        EditorCommandExecutor::execute(doc, *m_tab->history,
            m_tab->timeline->currentFrame(), MoveLayer{index, value});
        doc.setActiveLayer(value);
        break;
    case Action::MergeDown:
        pushFullHistory();
        doc.mergeLayerDown(index);
        break;
    case Action::Flatten:
        pushFullHistory();
        doc.flattenLayers();
        break;
    default:
        break;
    }
}

} // namespace Framenote
