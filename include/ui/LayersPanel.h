#pragma once

#include "core/DocumentTab.h"

#include <functional>

namespace Framenote {

// Layer list for the active document: visibility/lock toggles, rename,
// reorder (drag or menu), add/duplicate/delete/merge/flatten, and opacity.
// Structural changes, visibility, locking and renaming use the portable command
// gateway and are undoable. Opacity drag coalescing remains panel-local.
class LayersPanel {
public:
    LayersPanel(DocumentTab* tab, std::function<void()> beforeChange = {});

    void render(bool* open = nullptr);

private:
    void pushFullHistory();

    DocumentTab*          m_tab;
    std::function<void()> m_beforeChange;
};

} // namespace Framenote
