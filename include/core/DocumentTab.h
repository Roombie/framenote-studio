#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/Document.h"
#include "core/Timeline.h"
#include "core/History.h"
#include "core/Selection.h"
#include "renderer/CanvasRenderer.h"

namespace Framenote {

enum class FloatingSource {
    None,
    Selection,
    CanvasMove
};


struct DocumentTab {
    std::string                      name;
    std::unique_ptr<Document>        document;
    std::unique_ptr<Timeline>        timeline;
    std::unique_ptr<History>         history;
    std::unique_ptr<CanvasRenderer>  renderer;
    std::unique_ptr<Selection>       selection;

    // Independent playback head for the Preview panel.
    std::unique_ptr<Timeline>        previewTimeline;
    float previewSpeed    = 1.0f;
    int   previewZoomMode = 0;     // 0 = fit, otherwise integer zoom (1, 2, 4, 8)
    bool  previewChecker  = true;

    bool requestClose = false;

    // Canvas view state — persisted across frames
    float canvasZoom = 4.0f;
    float canvasPanX = 0.0f;
    float canvasPanY = 0.0f;

    // Canvas stroke state — persisted across frames
    bool canvasStrokeActive = false;
    int  canvasStrokeFrameIndex = -1;

    // Palette UI state — persisted across frames
    bool paletteEditingSecondary = false;
    bool paletteRemapHistoryPushed = false;

    // Palette multi-selection state — persisted across frames
    std::vector<int> paletteSelection;
    bool paletteGestureActive = false;
    bool paletteGestureSelecting = false;
    bool paletteGestureStartedOnSelected = false;
    int  paletteGestureStartIndex = -1;

    // Canvas input state — persisted across frames
    bool canvasToolDragArmed = false;

    // Scratch buffers reused every frame for layer compositing.
    std::vector<uint8_t> compositeScratch;
    std::vector<uint8_t> onionScratch;
    std::vector<uint8_t> previewScratch;

    // Layers panel state
    int  layerRenameIndex = -1;
    bool layerRenameFocus = false;
    char layerRenameBuffer[64] = {};

    // Timeline panel state
    int timelineScrolledFrame = -1;
    int pendingHoldValue = -1;

    // Floating selection (Move tool) — pixels lifted off the canvas
    bool                   hasFloating         = false;
    FloatingSource         floatingSource      = FloatingSource::None;
    bool                   floatCanvasErased   = false; // true if canvas pixels were cleared when float was lifted
    int                    floatOffsetX        = 0;
    int                    floatOffsetY        = 0;
    int                    floatStartX         = 0;
    int                    floatStartY         = 0;
    int                    floatW              = 0;
    int                    floatH              = 0;
    std::vector<uint8_t>   floatPixels;   // BGRA, floatW * floatH * 4

    bool ctrlDragActive = false;
    bool ctrlDragLifted = false;
    bool ctrlDragIsWhole = false;
    int ctrlDragLastX = 0;
    int ctrlDragLastY = 0;

    // Recovery/autosave state — persisted only during the app session
    std::string recoveryId;
    std::string recoveryPath;
    double lastAutosaveTime = 0.0;

    // Points the timeline's hold lookup at the document and copies the
    // document's playback mode and loop range into the timeline.
    void syncTimelineWithDocument();

    // Keeps the preview playback head aligned with the main timeline settings.
    void syncPreviewTimeline();

    static std::unique_ptr<DocumentTab> createBlank(
        SDL_Renderer* sdlRenderer,
        const std::string& name = "untitled",
        int w = 128,
        int h = 128,
        int fps = 8
    );
};

} // namespace Framenote
