#include "ui/PalettePanel.h"
#include "platform/PlatformDialogBridge.h"
#include "io/PaletteIO.h"
#include "io/Settings.h"
#include "core/PaletteOps.h"
#include "core/History.h"

#include <imgui.h>
#include <algorithm>
#include <cstdint>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace Framenote {

static ImVec4 toImVec4(Color c) {
    return {
        c.r / 255.0f,
        c.g / 255.0f,
        c.b / 255.0f,
        c.a / 255.0f
    };
}

static uint8_t toByte(float v) {
    v = std::clamp(v, 0.0f, 1.0f);
    return static_cast<uint8_t>(v * 255.0f + 0.5f);
}

static Color fromFloatColor(const float values[4]) {
    return {
        toByte(values[0]),
        toByte(values[1]),
        toByte(values[2]),
        toByte(values[3])
    };
}

static float safePanelWidth(float minWidth = 80.0f) {
    return std::max(minWidth, ImGui::GetContentRegionAvail().x - 18.0f);
}

static bool containsIndex(const std::vector<int>& values, int index) {
    return std::find(values.begin(), values.end(), index) != values.end();
}

static void addIndexUnique(std::vector<int>& values, int index) {
    if (!containsIndex(values, index)) {
        values.push_back(index);
    }
}

static void normalizeSelection(std::vector<int>& values, int paletteSize) {
    values.erase(
        std::remove_if(
            values.begin(),
            values.end(),
            [paletteSize](int idx) {
                return idx < 0 || idx >= paletteSize;
            }
        ),
        values.end()
    );

    std::sort(values.begin(), values.end());

    values.erase(
        std::unique(values.begin(), values.end()),
        values.end()
    );
}

static Color mixColor(Color a, Color b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);

    auto lerpByte = [t](uint8_t x, uint8_t y) -> uint8_t {
        float v = x + (y - x) * t;
        return static_cast<uint8_t>(std::clamp(v, 0.0f, 255.0f) + 0.5f);
    };

    return {
        lerpByte(a.r, b.r),
        lerpByte(a.g, b.g),
        lerpByte(a.b, b.b),
        a.a
    };
}

static Color shiftWarm(Color c, float amount) {
    amount = std::clamp(amount, 0.0f, 1.0f);

    int r = static_cast<int>(c.r + 45.0f * amount);
    int g = static_cast<int>(c.g + 18.0f * amount);
    int b = static_cast<int>(c.b - 28.0f * amount);

    return {
        static_cast<uint8_t>(std::clamp(r, 0, 255)),
        static_cast<uint8_t>(std::clamp(g, 0, 255)),
        static_cast<uint8_t>(std::clamp(b, 0, 255)),
        c.a
    };
}

static Color shiftCool(Color c, float amount) {
    amount = std::clamp(amount, 0.0f, 1.0f);

    int r = static_cast<int>(c.r - 28.0f * amount);
    int g = static_cast<int>(c.g + 10.0f * amount);
    int b = static_cast<int>(c.b + 45.0f * amount);

    return {
        static_cast<uint8_t>(std::clamp(r, 0, 255)),
        static_cast<uint8_t>(std::clamp(g, 0, 255)),
        static_cast<uint8_t>(std::clamp(b, 0, 255)),
        c.a
    };
}

static float luminance(Color c) {
    return (0.2126f * c.r + 0.7152f * c.g + 0.0722f * c.b) / 255.0f;
}

static Color outlineCandidate(Color c) {
    float luma = luminance(c);

    if (luma > 0.45f) {
        return mixColor(c, {0, 0, 0, c.a}, 0.75f);
    }

    return mixColor(c, {0, 0, 0, c.a}, 0.45f);
}

static void applyLabColor(
    PalettePanel& panel,
    Palette& palette,
    Document* document,
    Color color,
    bool& editingSecondary
) {
    int activeIndex = editingSecondary
        ? palette.secondaryIndex()
        : palette.primaryIndex();

    if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
        panel.setPaletteColor(activeIndex, color, false);
    }

    if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
        panel.setPaletteColor(palette.secondaryIndex(), color, false);
        editingSecondary = true;
    }

    if (ImGui::IsItemClicked(ImGuiMouseButton_Middle)) {
        palette.addColor(color);
        document->markDirty();
    }
}

static void drawLabSwatch(
    PalettePanel& panel,
    const char* label,
    Color color,
    Palette& palette,
    Document* document,
    bool& editingSecondary
) {
    ImGuiColorEditFlags flags =
        ImGuiColorEditFlags_NoTooltip |
        ImGuiColorEditFlags_NoPicker |
        ImGuiColorEditFlags_AlphaPreview |
        ImGuiColorEditFlags_NoOptions;

    ImGui::ColorButton(label, toImVec4(color), flags, {24, 24});

    applyLabColor(panel, palette, document, color, editingSecondary);

    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip(
            "%s\n#%02X%02X%02X%02X\nLeft-click: apply to active color\nRight-click: apply to Secondary\nMiddle-click: add to palette",
            label,
            color.r,
            color.g,
            color.b,
            color.a
        );
    }
}

static void renderColorRampSuggestions(
    PalettePanel& panel,
    Palette& palette,
    Document* document,
    bool& editingSecondary
) {
    Color base = editingSecondary
        ? palette.secondaryColor()
        : palette.primaryColor();

    int baseIndex = editingSecondary
        ? palette.secondaryIndex()
        : palette.primaryIndex();

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::TextDisabled("Color Lab");

    ImGui::Text(
        "Based on: %s %d",
        editingSecondary ? "Secondary" : "Primary",
        baseIndex
    );

    ImGui::TextDisabled("Left: active   Right: secondary   Middle: add");

    if (base.a == 0) {
        ImGui::Spacing();
        ImGui::TextWrapped("Transparent selected. Pick a visible color to generate ramps.");
        return;
    }

    Color black = {0, 0, 0, base.a};
    Color white = {255, 255, 255, base.a};

    Color shadow2   = mixColor(base, black, 0.70f);
    Color shadow1   = mixColor(base, black, 0.45f);
    Color darker    = mixColor(base, black, 0.25f);
    Color lighter   = mixColor(base, white, 0.30f);
    Color highlight = mixColor(base, white, 0.55f);
    Color warm      = shiftWarm(base, 0.75f);
    Color cool      = shiftCool(base, 0.75f);
    Color outline   = outlineCandidate(base);

    ImGui::Spacing();

    ImGui::Text("Ramp");

    drawLabSwatch(panel, "Shadow 2", shadow2, palette, document, editingSecondary);
    ImGui::SameLine();

    drawLabSwatch(panel, "Shadow 1", shadow1, palette, document, editingSecondary);
    ImGui::SameLine();

    drawLabSwatch(panel, "Darker", darker, palette, document, editingSecondary);
    ImGui::SameLine();

    drawLabSwatch(panel, "Base", base, palette, document, editingSecondary);
    ImGui::SameLine();

    drawLabSwatch(panel, "Lighter", lighter, palette, document, editingSecondary);
    ImGui::SameLine();

    drawLabSwatch(panel, "Highlight", highlight, palette, document, editingSecondary);

    ImGui::Spacing();

    ImGui::Text("Temperature");

    drawLabSwatch(panel, "Cooler", cool, palette, document, editingSecondary);
    ImGui::SameLine();

    drawLabSwatch(panel, "Warmer", warm, palette, document, editingSecondary);

    ImGui::Spacing();

    ImGui::Text("Utility");

    drawLabSwatch(panel, "Outline", outline, palette, document, editingSecondary);
}

PalettePanel::PalettePanel(DocumentTab* tab)
    : m_tab(tab)
    , m_document(tab->document.get())
    , m_editingSecondary(tab->paletteEditingSecondary)
    , m_selection(tab->paletteSelection)
    , m_gestureActive(tab->paletteGestureActive)
    , m_gestureSelecting(tab->paletteGestureSelecting)
    , m_gestureStartedOnSelected(tab->paletteGestureStartedOnSelected)
    , m_gestureStartIndex(tab->paletteGestureStartIndex)
{}

void PalettePanel::pushPaletteHistory() {
    if (m_tab && m_tab->history && m_tab->timeline)
        m_tab->history->push(History::capturePalette(*m_document, m_tab->timeline->currentFrame()));
}

void PalettePanel::setPaletteColor(int index, Color color, bool continuous) {
    Palette& palette = m_document->palette();

    if (index < 0 || index >= palette.size())
        return;

    const Color old = palette.color(index);

    if (old.r == color.r && old.g == color.g && old.b == color.b && old.a == color.a)
        return;

    const bool remap = Settings::instance().values().remapPixelsOnPaletteEdit;

    if (remap && m_tab && m_tab->history && m_tab->timeline) {
        // One full snapshot per gesture keeps a picker drag undoable in one step.
        if (!continuous || !m_tab->paletteRemapHistoryPushed) {
            m_tab->history->push(History::captureDocument(*m_document, m_tab->timeline->currentFrame()));
            m_tab->paletteRemapHistoryPushed = continuous;
        }

        PaletteOps::replaceColor(*m_document, old.toRGBA(), color.toRGBA());
    }

    palette.color(index) = color;
    m_document->markDirty();
}

void PalettePanel::render(bool* open) {
    ImGuiWindowFlags flags = ImGuiWindowFlags_None;

    if (!ImGui::Begin("Palette", open, flags)) {
        ImGui::End();
        return;
    }

    if (m_tab && !ImGui::IsAnyItemActive() &&
        !ImGui::IsMouseDown(ImGuiMouseButton_Left) &&
        !ImGui::IsMouseDown(ImGuiMouseButton_Right)) {
        m_tab->paletteRemapHistoryPushed = false;
    }

    ImGui::BeginChild(
        "##palette-scroll",
        ImVec2(0, 0),
        false,
        ImGuiWindowFlags_AlwaysVerticalScrollbar
    );

    Palette& palette = m_document->palette();

    renderColorSlots(palette);

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::TextDisabled("Palette");
    ImGui::Spacing();

    renderSwatchGrid(palette);

    ImGui::Spacing();
    renderToolbar(palette);

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::TextDisabled("Color chooser");
    ImGui::Spacing();

    renderColorChooser(palette);

    ImGui::EndChild();
    ImGui::End();
}

void PalettePanel::renderColorSlots(Palette& palette) {
    Color primary = palette.primaryColor();
    Color secondary = palette.secondaryColor();

    ImGui::TextDisabled("Primary / Secondary");

    ImGuiColorEditFlags flags =
        ImGuiColorEditFlags_NoTooltip |
        ImGuiColorEditFlags_NoPicker |
        ImGuiColorEditFlags_AlphaPreview |
        ImGuiColorEditFlags_NoOptions;

    ImDrawList* dl = ImGui::GetWindowDrawList();

    ImGui::Indent(4.0f);

    ImGui::PushID("primary-slot");
    ImGui::ColorButton("##primary", toImVec4(primary), flags, {42, 42});

    {
        ImVec2 min = ImGui::GetItemRectMin();
        ImVec2 max = ImGui::GetItemRectMax();

        if (!m_editingSecondary) {
            dl->AddRect(
                {min.x + 1.0f, min.y + 1.0f},
                {max.x - 1.0f, max.y - 1.0f},
                IM_COL32(255, 255, 255, 255),
                2.0f,
                0,
                2.0f
            );
        }
    }

    if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
        m_editingSecondary = false;
    }

    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip(
            "Primary color\nClick to edit Primary\n#%02X%02X%02X%02X",
            primary.r,
            primary.g,
            primary.b,
            primary.a
        );
    }

    ImGui::PopID();

    ImGui::SameLine();

    ImGui::PushID("secondary-slot");
    ImGui::ColorButton("##secondary", toImVec4(secondary), flags, {42, 42});

    {
        ImVec2 min = ImGui::GetItemRectMin();
        ImVec2 max = ImGui::GetItemRectMax();

        if (m_editingSecondary) {
            dl->AddRect(
                {min.x + 1.0f, min.y + 1.0f},
                {max.x - 1.0f, max.y - 1.0f},
                IM_COL32(0, 190, 255, 255),
                2.0f,
                0,
                2.0f
            );
        }
    }

    if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
        m_editingSecondary = true;
    }

    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip(
            "Secondary color\nClick to edit Secondary\n#%02X%02X%02X%02X",
            secondary.r,
            secondary.g,
            secondary.b,
            secondary.a
        );
    }

    ImGui::PopID();

    ImGui::SameLine();

    ImGui::BeginGroup();

    ImGui::Text("P: %d", palette.primaryIndex());
    ImGui::Text("S: %d", palette.secondaryIndex());

    if (ImGui::SmallButton("Swap")) {
        int p = palette.primaryIndex();
        int s = palette.secondaryIndex();

        palette.selectPrimaryIndex(s);
        palette.selectSecondaryIndex(p);

        m_document->markDirty();
    }

    ImGui::EndGroup();

    ImGui::Unindent(4.0f);

    ImGui::TextDisabled(
        "P #%02X%02X%02X%02X",
        primary.r,
        primary.g,
        primary.b,
        primary.a
    );

    ImGui::TextDisabled(
        "S #%02X%02X%02X%02X",
        secondary.r,
        secondary.g,
        secondary.b,
        secondary.a
    );
}

void PalettePanel::renderSwatchGrid(Palette& palette) {
    normalizeSelection(m_selection, palette.size());

    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        m_selection.clear();
        m_gestureActive = false;
        m_gestureSelecting = false;
        m_gestureStartedOnSelected = false;
        m_gestureStartIndex = -1;
    }

    float availW      = safePanelWidth(80.0f);
    float itemSpacing = ImGui::GetStyle().ItemSpacing.x;

    int cols = static_cast<int>((availW + itemSpacing) / (SWATCH_SIZE + itemSpacing));

    if (cols < 1)
        cols = 1;

    int deleteIndex = -1;

    std::vector<int> deleteGroup;
    std::vector<int> moveGroup;
    int moveTo = -1;

    ImDrawList* dl = ImGui::GetWindowDrawList();

    ImGui::Indent(4.0f);

    for (int i = 0; i < palette.size(); ++i) {
        Color col = palette.color(i);
        ImVec4 swatchColor = toImVec4(col);

        bool wasSelectedBeforeInput = containsIndex(m_selection, i);

        ImGui::PushID(i);

        ImGuiColorEditFlags flags =
            ImGuiColorEditFlags_NoTooltip |
            ImGuiColorEditFlags_NoPicker |
            ImGuiColorEditFlags_AlphaPreview |
            ImGuiColorEditFlags_NoOptions;

        ImGui::ColorButton("##swatch", swatchColor, flags, {SWATCH_SIZE, SWATCH_SIZE});

        ImVec2 min = ImGui::GetItemRectMin();
        ImVec2 max = ImGui::GetItemRectMax();

        bool mouseOverSwatch = ImGui::IsMouseHoveringRect(min, max, true);

        bool isPrimary   = i == palette.primaryIndex();
        bool isSecondary = i == palette.secondaryIndex();
        bool isSelected  = containsIndex(m_selection, i);

        if (isSelected) {
            dl->AddRect(
                {min.x - 1.0f, min.y - 1.0f},
                {max.x + 1.0f, max.y + 1.0f},
                IM_COL32(255, 210, 80, 255),
                2.0f,
                0,
                2.0f
            );
        }

        if (isPrimary) {
            dl->AddRect(
                {min.x + 1.0f, min.y + 1.0f},
                {max.x - 1.0f, max.y - 1.0f},
                IM_COL32(255, 255, 255, 255),
                2.0f,
                0,
                2.0f
            );
        }

        if (isSecondary) {
            dl->AddRect(
                {min.x + 3.0f, min.y + 3.0f},
                {max.x - 3.0f, max.y - 3.0f},
                IM_COL32(0, 190, 255, 255),
                2.0f,
                0,
                2.0f
            );
        }

        if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
            palette.selectPrimaryIndex(i);
            m_editingSecondary = false;

            m_gestureActive = true;
            m_gestureSelecting = false;
            m_gestureStartedOnSelected = wasSelectedBeforeInput;
            m_gestureStartIndex = i;

            if (!wasSelectedBeforeInput) {
                m_selection.clear();
                m_selection.push_back(i);
            }
        }

        if (ImGui::IsItemClicked(ImGuiMouseButton_Right) && !ImGui::GetIO().KeyShift) {
            palette.selectSecondaryIndex(i);
            m_editingSecondary = true;

            m_selection.clear();
            m_selection.push_back(i);

            m_gestureActive = false;
            m_gestureSelecting = false;
            m_gestureStartedOnSelected = false;
            m_gestureStartIndex = -1;
        }

        if (mouseOverSwatch &&
            m_gestureActive &&
            !m_gestureStartedOnSelected &&
            ImGui::IsMouseDown(ImGuiMouseButton_Left) &&
            ImGui::IsMouseDragging(ImGuiMouseButton_Left, 2.0f)) {

            m_gestureSelecting = true;

            if (m_gestureStartIndex >= 0) {
                addIndexUnique(m_selection, m_gestureStartIndex);
            }

            addIndexUnique(m_selection, i);
        }

        bool canDragGroup =
            containsIndex(m_selection, i) &&
            !m_selection.empty() &&
            (!m_gestureActive || m_gestureStartedOnSelected);

        if (canDragGroup &&
            ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID)) {
            normalizeSelection(m_selection, palette.size());

            std::vector<int> payload = m_selection;

            if (payload.empty()) {
                payload.push_back(i);
            }

            ImGui::SetDragDropPayload(
                "FRAMENOTE_PALETTE_COLORS",
                payload.data(),
                static_cast<int>(payload.size() * sizeof(int))
            );

            if (payload.size() == 1) {
                ImGui::Text("Move 1 color");
            }
            else {
                ImGui::Text("Move %d colors", static_cast<int>(payload.size()));
            }

            int previewCount = std::min(static_cast<int>(payload.size()), 8);

            for (int p = 0; p < previewCount; ++p) {
                if (p > 0)
                    ImGui::SameLine();

                int idx = payload[p];

                if (idx >= 0 && idx < palette.size()) {
                    ImGui::ColorButton(
                        ("##drag-preview" + std::to_string(p)).c_str(),
                        toImVec4(palette.color(idx)),
                        flags,
                        {SWATCH_SIZE, SWATCH_SIZE}
                    );
                }
            }

            if (payload.size() > 8) {
                ImGui::SameLine();
                ImGui::Text("+%d", static_cast<int>(payload.size()) - 8);
            }

            ImGui::TextDisabled("Drop on another color to reorder");
            ImGui::TextDisabled("Drop on trash to delete");

            ImGui::EndDragDropSource();
        }

        if (ImGui::BeginDragDropTarget()) {
            if (const ImGuiPayload* payload =
                    ImGui::AcceptDragDropPayload("FRAMENOTE_PALETTE_COLORS")) {
                int count = payload->DataSize / static_cast<int>(sizeof(int));

                if (count > 0) {
                    const int* data = static_cast<const int*>(payload->Data);

                    moveGroup.assign(data, data + count);
                    moveTo = i;
                }
            }

            ImGui::EndDragDropTarget();
        }

        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip(
                "Color %d\n#%02X%02X%02X%02X\nLeft-click: primary\nRight-click: secondary\nDrag across: select multiple\nDrag selected: reorder/delete\nShift + right-click: menu",
                i,
                col.r,
                col.g,
                col.b,
                col.a
            );

            if (ImGui::GetIO().KeyShift && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
                ImGui::OpenPopup("##swatchMenu");
            }
        }

        if (ImGui::BeginPopup("##swatchMenu")) {
            if (ImGui::MenuItem("Set as Primary")) {
                palette.selectPrimaryIndex(i);
                m_editingSecondary = false;

                m_selection.clear();
                m_selection.push_back(i);
            }

            if (ImGui::MenuItem("Set as Secondary")) {
                palette.selectSecondaryIndex(i);
                m_editingSecondary = true;

                m_selection.clear();
                m_selection.push_back(i);
            }

            if (ImGui::MenuItem("Duplicate")) {
                palette.addColor(col);
                m_document->markDirty();
            }

            ImGui::Separator();

            bool selectedGroupContainsThis =
                containsIndex(m_selection, i) &&
                m_selection.size() > 1;

            if (selectedGroupContainsThis) {
                bool canDeleteGroup =
                    palette.size() > static_cast<int>(m_selection.size());

                if (ImGui::MenuItem("Delete Selected", nullptr, false, canDeleteGroup)) {
                    deleteGroup = m_selection;
                }
            }
            else {
                bool canDelete = palette.size() > 1;

                if (ImGui::MenuItem("Delete", nullptr, false, canDelete)) {
                    deleteIndex = i;
                }
            }

            ImGui::EndPopup();
        }

        if ((i + 1) % cols != 0)
            ImGui::SameLine();

        ImGui::PopID();
    }

    if (palette.size() % cols != 0)
        ImGui::SameLine();

    if (ImGui::Button("+##add-color", {SWATCH_SIZE, SWATCH_SIZE})) {
        palette.addColor({0, 0, 0, 255});

        int newIdx = palette.size() - 1;

        palette.selectPrimaryIndex(newIdx);
        m_editingSecondary = false;

        m_selection.clear();
        m_selection.push_back(newIdx);

        m_document->markDirty();
    }

    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Add color");
    }

    ImGui::Unindent(4.0f);

    if (m_gestureActive && ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
        m_gestureActive = false;
        m_gestureSelecting = false;
        m_gestureStartedOnSelected = false;
        m_gestureStartIndex = -1;

        normalizeSelection(m_selection, palette.size());
    }

    ImGui::Spacing();

    if (!m_selection.empty()) {
        if (m_selection.size() == 1) {
            ImGui::TextDisabled("1 color selected");
        }
        else {
            ImGui::TextDisabled(
                "%d colors selected",
                static_cast<int>(m_selection.size())
            );
        }

        ImGui::SameLine();

        if (ImGui::SmallButton("Clear##palette-selection")) {
            m_selection.clear();
        }
    }

    bool canDelete = palette.size() > 1;

    ImGui::BeginDisabled(!canDelete);

    ImVec2 trashSize = {
        safePanelWidth(120.0f),
        30.0f
    };

    ImGui::Button("Drop color here to delete", trashSize);

    ImVec2 trashMin = ImGui::GetItemRectMin();
    ImVec2 trashMax = ImGui::GetItemRectMax();

    if (ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload* payload =
                ImGui::AcceptDragDropPayload("FRAMENOTE_PALETTE_COLORS")) {
            int count = payload->DataSize / static_cast<int>(sizeof(int));

            if (count > 0) {
                const int* data = static_cast<const int*>(payload->Data);
                deleteGroup.assign(data, data + count);
            }
        }

        ImGui::EndDragDropTarget();
    }

    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Drag selected palette color(s) here to delete");
    }

    ImGui::EndDisabled();

    dl->AddRect(
        trashMin,
        trashMax,
        canDelete ? IM_COL32(180, 80, 80, 180) : IM_COL32(80, 80, 80, 120),
        4.0f,
        0,
        1.5f
    );

    if (!moveGroup.empty() && moveTo >= 0) {
        std::vector<int> newSelection = palette.moveColors(moveGroup, moveTo);

        m_selection = std::move(newSelection);

        m_gestureActive = false;
        m_gestureSelecting = false;
        m_gestureStartedOnSelected = false;
        m_gestureStartIndex = -1;

        m_document->markDirty();
    }

    if (!deleteGroup.empty() && palette.size() > 1) {
        palette.removeColors(deleteGroup);

        m_selection.clear();

        m_gestureActive = false;
        m_gestureSelecting = false;
        m_gestureStartedOnSelected = false;
        m_gestureStartIndex = -1;

        m_document->markDirty();
    }

    if (deleteIndex >= 0 && palette.size() > 1) {
        palette.removeColor(deleteIndex);

        m_selection.clear();

        m_gestureActive = false;
        m_gestureSelecting = false;
        m_gestureStartedOnSelected = false;
        m_gestureStartIndex = -1;

        m_document->markDirty();
    }
}

void PalettePanel::renderColorChooser(Palette& palette) {
    int primaryIndex = palette.primaryIndex();
    int secondaryIndex = palette.secondaryIndex();

    if (primaryIndex < 0 || primaryIndex >= palette.size())
        return;

    if (secondaryIndex < 0 || secondaryIndex >= palette.size())
        return;

    Color& primary = palette.color(primaryIndex);
    Color& secondary = palette.color(secondaryIndex);

    float primaryEdit[4] = {
        primary.r / 255.0f,
        primary.g / 255.0f,
        primary.b / 255.0f,
        primary.a / 255.0f
    };

    float secondaryEdit[4] = {
        secondary.r / 255.0f,
        secondary.g / 255.0f,
        secondary.b / 255.0f,
        secondary.a / 255.0f
    };

    ImGuiColorEditFlags pickerFlags =
        ImGuiColorEditFlags_AlphaBar |
        ImGuiColorEditFlags_DisplayRGB |
        ImGuiColorEditFlags_InputRGB |
        ImGuiColorEditFlags_NoSidePreview |
        ImGuiColorEditFlags_NoSmallPreview |
        ImGuiColorEditFlags_NoLabel |
        ImGuiColorEditFlags_NoOptions;

    ImGuiColorEditFlags editFlags =
        ImGuiColorEditFlags_AlphaBar |
        ImGuiColorEditFlags_DisplayRGB |
        ImGuiColorEditFlags_InputRGB |
        ImGuiColorEditFlags_AlphaPreview |
        ImGuiColorEditFlags_NoOptions;

    ImGui::TextWrapped(
        "Primary box edits Primary. Secondary box edits Secondary."
    );
    ImGui::TextWrapped(
        "Left-drag picker: Primary. Right-drag picker: Secondary."
    );

    bool leftMouseActive =
        ImGui::IsMouseDown(ImGuiMouseButton_Left) ||
        ImGui::IsMouseClicked(ImGuiMouseButton_Left) ||
        ImGui::IsMouseReleased(ImGuiMouseButton_Left);

    bool rightMouseActive =
        ImGui::IsMouseDown(ImGuiMouseButton_Right) ||
        ImGui::IsMouseClicked(ImGuiMouseButton_Right) ||
        ImGui::IsMouseReleased(ImGuiMouseButton_Right);

    bool editingSecondaryNow =
        rightMouseActive ||
        (!leftMouseActive && m_editingSecondary);

    float pickerEdit[4] = {
        editingSecondaryNow ? secondaryEdit[0] : primaryEdit[0],
        editingSecondaryNow ? secondaryEdit[1] : primaryEdit[1],
        editingSecondaryNow ? secondaryEdit[2] : primaryEdit[2],
        editingSecondaryNow ? secondaryEdit[3] : primaryEdit[3]
    };

    ImGui::Spacing();

    ImGui::TextDisabled(
        editingSecondaryNow
            ? "Editing: Secondary"
            : "Editing: Primary"
    );

    float availW = safePanelWidth(80.0f);
    float pickerW = availW;

    if (pickerW > 220.0f)
        pickerW = 220.0f;

    if (pickerW < 120.0f)
        pickerW = availW;

    if (pickerW < 80.0f)
        pickerW = 80.0f;

    bool changed = false;

    ImGui::PushItemWidth(pickerW);

    if (rightMouseActive) {
        ImGuiIO& io = ImGui::GetIO();

        bool oldMouseDown0 = io.MouseDown[0];
        bool oldMouseClicked0 = io.MouseClicked[0];
        bool oldMouseReleased0 = io.MouseReleased[0];
        bool oldMouseDoubleClicked0 = io.MouseDoubleClicked[0];

        float oldMouseDownDuration0 = io.MouseDownDuration[0];
        float oldMouseDownDurationPrev0 = io.MouseDownDurationPrev[0];

        ImVec2 oldMouseClickedPos0 = io.MouseClickedPos[0];
        float oldMouseDragMaxDistanceSqr0 = io.MouseDragMaxDistanceSqr[0];

        io.MouseDown[0] = io.MouseDown[1];
        io.MouseClicked[0] = io.MouseClicked[1];
        io.MouseReleased[0] = io.MouseReleased[1];
        io.MouseDoubleClicked[0] = io.MouseDoubleClicked[1];

        io.MouseDownDuration[0] = io.MouseDownDuration[1];
        io.MouseDownDurationPrev[0] = io.MouseDownDurationPrev[1];

        io.MouseClickedPos[0] = io.MouseClickedPos[1];
        io.MouseDragMaxDistanceSqr[0] = io.MouseDragMaxDistanceSqr[1];

        changed = ImGui::ColorPicker4(
            "##shared-primary-secondary-picker",
            pickerEdit,
            pickerFlags
        );

        io.MouseDown[0] = oldMouseDown0;
        io.MouseClicked[0] = oldMouseClicked0;
        io.MouseReleased[0] = oldMouseReleased0;
        io.MouseDoubleClicked[0] = oldMouseDoubleClicked0;

        io.MouseDownDuration[0] = oldMouseDownDuration0;
        io.MouseDownDurationPrev[0] = oldMouseDownDurationPrev0;

        io.MouseClickedPos[0] = oldMouseClickedPos0;
        io.MouseDragMaxDistanceSqr[0] = oldMouseDragMaxDistanceSqr0;
    }
    else {
        changed = ImGui::ColorPicker4(
            "##shared-primary-secondary-picker",
            pickerEdit,
            pickerFlags
        );
    }

    ImGui::PopItemWidth();

    bool pickerHovered = ImGui::IsItemHovered();

    if (pickerHovered) {
        if (rightMouseActive) {
            m_editingSecondary = true;
        }
        else if (leftMouseActive) {
            m_editingSecondary = false;
        }
    }

    if (changed) {
        if (editingSecondaryNow) {
            setPaletteColor(secondaryIndex, fromFloatColor(pickerEdit), true);
            m_editingSecondary = true;
        }
        else {
            setPaletteColor(primaryIndex, fromFloatColor(pickerEdit), true);
            m_editingSecondary = false;
        }
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::Text("Primary");

    ImGui::PushItemWidth(safePanelWidth(80.0f));

    if (ImGui::ColorEdit4("##primary-edit", primaryEdit, editFlags)) {
        setPaletteColor(primaryIndex, fromFloatColor(primaryEdit), true);
        m_editingSecondary = false;
    }

    ImGui::PopItemWidth();

    ImGui::Spacing();

    ImGui::Text("Secondary");

    ImGui::PushItemWidth(safePanelWidth(80.0f));

    if (ImGui::ColorEdit4("##secondary-edit", secondaryEdit, editFlags)) {
        setPaletteColor(secondaryIndex, fromFloatColor(secondaryEdit), true);
        m_editingSecondary = true;
    }

    ImGui::PopItemWidth();

    (void)primary;
    (void)secondary;

    renderColorRampSuggestions(*this, palette, m_document, m_editingSecondary);
}

void PalettePanel::renderToolbar(Palette& palette) {
    static std::string status;

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    float safeW = safePanelWidth(140.0f);
    float spacing = ImGui::GetStyle().ItemSpacing.x;
    float btnW = (safeW - spacing * 3.0f) / 4.0f;

    if (btnW < 40.0f)
        btnW = 40.0f;

    auto currentColors = [&]() {
        std::vector<Color> colors;
        colors.reserve(static_cast<size_t>(palette.size()));
        for (int i = 0; i < palette.size(); ++i) colors.push_back(palette.color(i));
        return colors;
    };

    auto applyColors = [&](std::vector<Color> colors, const std::string& message) {
        if (colors.empty())
            return;
        pushPaletteHistory();
        palette.setColors(std::move(colors));
        m_selection.clear();
        m_gestureActive = false;
        m_gestureSelecting = false;
        m_gestureStartedOnSelected = false;
        m_gestureStartIndex = -1;
        m_document->markDirty();
        status = message;
    };

    // ── Presets ──────────────────────────────────────────────────────────────
    if (ImGui::Button("Presets##palette", {btnW, 0}))
        ImGui::OpenPopup("##PalettePresets");
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Replace the palette with a built-in one (undoable)");

    if (ImGui::BeginPopup("##PalettePresets")) {
        for (const auto& preset : palettePresets()) {
            const std::string label = preset.name + "  (" + std::to_string(preset.colors.size()) + ")";
            if (ImGui::MenuItem(label.c_str()))
                applyColors(preset.colors, "Loaded preset: " + preset.name);
        }
        ImGui::EndPopup();
    }

    ImGui::SameLine();

    // ── Import ───────────────────────────────────────────────────────────────
    if (ImGui::Button("Import##palette", {btnW, 0})) {
        std::string path = chooseOpenPath(
            "Palette Files (pal, gpl, txt, hex)\0*.pal;*.gpl;*.txt;*.hex\0All Files\0*.*\0",
            "Import Palette"
        );

        if (!path.empty()) {
            std::vector<Color> colors;
            std::string error;
            PaletteIO::Format format = PaletteIO::Format::Auto;

            if (PaletteIO::load(path, colors, error, &format))
                applyColors(colors, std::string("Imported ") + PaletteIO::formatName(format) +
                                    " (" + std::to_string(colors.size()) + " colors)");
            else
                status = "Import failed: " + error;
        }
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Framenote .pal, GIMP .gpl, JASC .pal, Paint.NET .txt, hex list .hex");

    ImGui::SameLine();

    // ── Export ───────────────────────────────────────────────────────────────
    if (ImGui::Button("Export##palette", {btnW, 0}))
        ImGui::OpenPopup("##PaletteExport");

    if (ImGui::BeginPopup("##PaletteExport")) {
        struct ExportItem { const char* label; PaletteIO::Format format; const char* filter; const char* ext; };
        const ExportItem items[] = {
            { "Framenote palette (.pal)", PaletteIO::Format::Framenote,   "Framenote Palette\0*.pal\0All Files\0*.*\0", "pal" },
            { "GIMP palette (.gpl)",      PaletteIO::Format::GimpGpl,     "GIMP Palette\0*.gpl\0All Files\0*.*\0",      "gpl" },
            { "JASC palette (.pal)",      PaletteIO::Format::JascPal,     "JASC Palette\0*.pal\0All Files\0*.*\0",      "pal" },
            { "Paint.NET palette (.txt)", PaletteIO::Format::PaintNetTxt, "Paint.NET Palette\0*.txt\0All Files\0*.*\0", "txt" },
            { "Hex list (.hex)",          PaletteIO::Format::Hex,         "Hex Palette\0*.hex\0All Files\0*.*\0",       "hex" },
        };
        for (const auto& item : items) {
            if (!ImGui::MenuItem(item.label))
                continue;
            std::string path = chooseSavePath(item.filter, item.ext, "Export Palette");
            if (path.empty())
                continue;
            std::string error;
            if (PaletteIO::save(path, currentColors(), item.format, error))
                status = std::string("Exported ") + PaletteIO::formatName(item.format);
            else
                status = "Export failed: " + error;
        }
        ImGui::EndPopup();
    }

    ImGui::SameLine();

    // ── More ─────────────────────────────────────────────────────────────────
    if (ImGui::Button("More##palette", {btnW, 0}))
        ImGui::OpenPopup("##PaletteMore");

    if (ImGui::BeginPopup("##PaletteMore")) {
        if (ImGui::MenuItem("Palette from Sprite")) {
            std::vector<Color> colors = PaletteOps::extractColors(*m_document, 255);
            if (colors.empty()) {
                status = "No opaque pixels found in the sprite";
            }
            else {
                colors.insert(colors.begin(), Color::transparent());
                applyColors(std::move(colors), "Palette built from the sprite's colors");
            }
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Collect every color used by any frame or layer, most used first");

        ImGui::Separator();

        if (ImGui::MenuItem("Sort by Hue"))
            applyColors(PaletteOps::sortedByHue(currentColors()), "Sorted by hue");

        if (ImGui::MenuItem("Sort by Lightness"))
            applyColors(PaletteOps::sortedByLightness(currentColors()), "Sorted by lightness");

        if (ImGui::MenuItem("Remove Duplicates")) {
            std::vector<Color> colors = PaletteOps::withoutDuplicates(currentColors());
            if (static_cast<int>(colors.size()) == palette.size())
                status = "No duplicate colors";
            else
                applyColors(std::move(colors), "Removed duplicate colors");
        }

        if (ImGui::MenuItem("Remove Unused Colors")) {
            std::vector<Color> colors = currentColors();
            std::vector<bool> used = PaletteOps::usedFlags(*m_document, colors);
            std::vector<Color> kept;
            for (int i = 0; i < static_cast<int>(colors.size()); ++i) {
                const bool keep = used[static_cast<size_t>(i)] || colors[i].a == 0 ||
                                  i == palette.primaryIndex() || i == palette.secondaryIndex();
                if (keep) kept.push_back(colors[i]);
            }
            if (kept.size() == colors.size())
                status = "Every color is in use";
            else
                applyColors(std::move(kept), "Removed " + std::to_string(colors.size() - kept.size()) + " unused colors");
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Keeps transparent entries and the primary/secondary colors");

        ImGui::Separator();

        if (ImGui::MenuItem("Reset to Default Palette")) {
            Palette fresh;
            fresh.loadDefault();
            std::vector<Color> colors;
            for (int i = 0; i < fresh.size(); ++i) colors.push_back(fresh.color(i));
            applyColors(std::move(colors), "Palette reset to default");
        }

        ImGui::Separator();

        bool remap = Settings::instance().values().remapPixelsOnPaletteEdit;
        if (ImGui::Checkbox("Remap pixels when editing colors", &remap)) {
            Settings::instance().values().remapPixelsOnPaletteEdit = remap;
            Settings::instance().save();
        }
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Editing a palette color also recolors every pixel that used it (undoable)");

        ImGui::EndPopup();
    }

    if (!status.empty()) {
        ImGui::Spacing();
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + safeW);
        ImGui::TextDisabled("%s", status.c_str());
        ImGui::PopTextWrapPos();
    }
}

} // namespace Framenote
