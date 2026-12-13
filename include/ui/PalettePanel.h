#pragma once

#include "core/DocumentTab.h"

#include <vector>

namespace Framenote {

// Palette editor: primary/secondary slots, swatch grid with multi-select,
// drag reorder/delete, color picker, color lab ramps, and a toolbar with
// presets, import/export (Framenote, GIMP, JASC, Paint.NET, hex), palette
// from sprite, sorting, de-duplication, unused-color cleanup, and optional
// pixel remapping when a color is edited. Palette operations from the toolbar
// are undoable; direct swatch edits are undoable only when remapping is on.
class PalettePanel {
public:
    explicit PalettePanel(DocumentTab* tab);

    void render(bool* open = nullptr);

    // Changes one palette entry, remapping document pixels when the
    // preference is enabled. `continuous` groups slider drags into one undo.
    void setPaletteColor(int index, Color color, bool continuous);

private:
    void renderColorSlots(Palette& palette);
    void renderSwatchGrid(Palette& palette);
    void renderColorChooser(Palette& palette);
    void renderToolbar(Palette& palette);
    void pushPaletteHistory();

    DocumentTab* m_tab;
    Document*    m_document;
    bool&        m_editingSecondary;

    std::vector<int>& m_selection;
    bool&             m_gestureActive;
    bool&             m_gestureSelecting;
    bool&             m_gestureStartedOnSelected;
    int&              m_gestureStartIndex;

    static constexpr float SWATCH_SIZE = 20.0f;
};

} // namespace Framenote
