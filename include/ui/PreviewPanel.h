#pragma once

#include "core/DocumentTab.h"

namespace Framenote {

// Real-time animation preview with its own playback head, zoom, and speed.
// While paused it mirrors the frame being edited; while playing it loops the
// animation (honoring holds, playback mode, and loop range) independently of
// the canvas so you can keep drawing.
class PreviewPanel {
public:
    explicit PreviewPanel(DocumentTab* tab) : m_tab(tab) {}

    void render(bool* open = nullptr);

private:
    DocumentTab* m_tab;
};

} // namespace Framenote
