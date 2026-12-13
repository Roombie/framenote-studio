#pragma once

#include "core/DocumentTab.h"
#include "ui/IconLoader.h"

#include <functional>
#include <imgui.h>

namespace Framenote {

// Playback controls plus the frame strip: live composite thumbnails, holds,
// insert/duplicate/delete/reorder (drag or menu), loop range markers, and
// playback mode. Structural edits are deferred until after the strip renders.
class TimelinePanel {
public:
    TimelinePanel(DocumentTab* tab, ToolIcons* icons = nullptr,
                  std::function<void()> beforeChange = {}, float thumbSize = 48.0f);

    void render(bool* open = nullptr);

private:
    void renderPlaybackControls();
    void renderFrameStrip();

    // Helper: renders an icon button with text fallback
    bool iconButton(const char* id, SDL_Texture* icon,
                    const char* fallback, ImVec2 size, const char* tooltip);

    void prepareChange();
    void pushFullHistory();

    DocumentTab* m_tab;
    Document*    m_document;
    Timeline*    m_timeline;
    History*     m_history;
    ToolIcons*   m_icons;
    std::function<void()> m_beforeChange;
    float        m_thumbSize;
};

} // namespace Framenote
