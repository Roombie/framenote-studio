#include "ui/CanvasPanel.h"

#include "core/Palette.h"
#include "core/Selection.h"
#include "core/DocumentTab.h"

#include "tools/SelectionTool.h"
#include "tools/MoveTool.h"

#include <imgui.h>
#include <algorithm>
#include <cmath>
#include <utility>

namespace Framenote {

namespace {

float fnClamp(float val, float lo, float hi) {
    if (val < lo) return lo;
    if (val > hi) return hi;
    return val;
}

} // namespace

// ─────────────────────────────────────────────────────────────────────────────
// Input handling
// ─────────────────────────────────────────────────────────────────────────────

void CanvasPanel::handleKeyboardShortcuts(bool ctrlHeld, bool popupOpen) {
    ImGuiIO& io = ImGui::GetIO();

    if (ctrlHeld || io.WantTextInput || popupOpen || m_strokeActive || (m_tab && m_tab->ctrlDragActive))
        return;

    // Shift+letter chords belong to the main window (transforms, new layer).
    const bool shiftHeld = io.KeyShift;

    if (!shiftHeld && ImGui::IsKeyPressed(ImGuiKey_B, false)) {
        commitFloatIfNeeded();
        m_toolManager->selectTool(ToolType::Pencil);
    }

    if (!shiftHeld && ImGui::IsKeyPressed(ImGuiKey_E, false)) {
        commitFloatIfNeeded();
        m_toolManager->selectTool(ToolType::Eraser);
    }

    if (!shiftHeld && ImGui::IsKeyPressed(ImGuiKey_F, false)) {
        commitFloatIfNeeded();
        m_toolManager->selectTool(ToolType::Fill);
    }

    if (!shiftHeld && ImGui::IsKeyPressed(ImGuiKey_I, false)) {
        commitFloatIfNeeded();
        m_toolManager->selectTool(ToolType::Eyedropper);
    }

    if (!shiftHeld && ImGui::IsKeyPressed(ImGuiKey_L, false)) {
        commitFloatIfNeeded();
        m_toolManager->selectTool(ToolType::Line);
    }

    if (!shiftHeld && ImGui::IsKeyPressed(ImGuiKey_R, false)) {
        commitFloatIfNeeded();
        m_toolManager->selectTool(ToolType::Rectangle);
    }

    if (!shiftHeld && ImGui::IsKeyPressed(ImGuiKey_O, false)) {
        commitFloatIfNeeded();
        m_toolManager->selectTool(ToolType::Ellipse);
    }

    if (!shiftHeld && ImGui::IsKeyPressed(ImGuiKey_M, false)) {
        commitFloatIfNeeded();
        m_toolManager->selectTool(ToolType::Select);
    }

    if (!shiftHeld && ImGui::IsKeyPressed(ImGuiKey_V, false)) {
        commitFloatIfNeeded();
        m_toolManager->selectTool(ToolType::Move);
    }

    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        commitFloatIfNeeded();

        if (m_selection)
            m_selection->clear();
    }

    if (ImGui::IsKeyPressed(ImGuiKey_Delete, false) ||
        ImGui::IsKeyPressed(ImGuiKey_Backspace, false)) {
        deleteSelectionOrFrame();
    }

    if (ImGui::IsKeyPressed(ImGuiKey_Enter, false) ||
        ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false)) {
        if (m_tab && m_tab->hasFloating) {
            commitFloatIfNeeded();
        }
        else {
            m_timeline->isPlaying()
                ? m_timeline->pause()
                : m_timeline->play();
        }
    }

    if (ImGui::IsKeyPressed(ImGuiKey_LeftBracket, false)) {
        m_toolManager->setBrushSize(m_toolManager->brushSize() - 1);
    }

    if (ImGui::IsKeyPressed(ImGuiKey_RightBracket, false)) {
        m_toolManager->setBrushSize(m_toolManager->brushSize() + 1);
    }

    if (!m_strokeActive && !(m_tab && m_tab->ctrlDragActive) &&
        ImGui::IsKeyPressed(ImGuiKey_RightArrow, false)) {
        commitFloatIfNeeded();
        m_timeline->pause();
        if (io.KeyShift) m_timeline->setCurrentFrame(m_timeline->frameCount() - 1);
        else m_timeline->nextFrame();
    }

    if (!m_strokeActive && !(m_tab && m_tab->ctrlDragActive) &&
        ImGui::IsKeyPressed(ImGuiKey_LeftArrow, false)) {
        commitFloatIfNeeded();
        m_timeline->pause();
        if (io.KeyShift) m_timeline->setCurrentFrame(0);
        else m_timeline->prevFrame();
    }


}

void CanvasPanel::handleZoomInput(
    const ImVec2& mousePos,
    const ImVec2& panelPos,
    const ImVec2& panelSize,
    bool inWindow,
    bool ctrlHeld,
    bool popupOpen
) {
    ImGuiIO& io = ImGui::GetIO();

    if (inWindow && !io.WantTextInput && !popupOpen) {
        if (ImGui::IsKeyPressed(ImGuiKey_Equal, false) ||
            ImGui::IsKeyPressed(ImGuiKey_KeypadAdd, false)) {
            float oldZoom = m_zoom;
            float step = m_zoom < 2.0f ? 0.25f : (m_zoom < 8.0f ? 0.5f : 1.0f);

            m_zoom = fnClamp(m_zoom + step, 0.25f, 64.0f);
            m_panX = m_panX * (m_zoom / oldZoom);
            m_panY = m_panY * (m_zoom / oldZoom);
        }

        if (ImGui::IsKeyPressed(ImGuiKey_Minus, false) ||
            ImGui::IsKeyPressed(ImGuiKey_KeypadSubtract, false)) {
            float oldZoom = m_zoom;
            float step = m_zoom <= 2.0f ? 0.25f : (m_zoom <= 8.0f ? 0.5f : 1.0f);

            m_zoom = fnClamp(m_zoom - step, 0.25f, 64.0f);
            m_panX = m_panX * (m_zoom / oldZoom);
            m_panY = m_panY * (m_zoom / oldZoom);
        }

        if (ctrlHeld && ImGui::IsKeyPressed(ImGuiKey_0, false)) {
            m_zoom = 1.0f;
            m_panX = 0.0f;
            m_panY = 0.0f;
        }
    }

    if (inWindow && !popupOpen && io.MouseWheel != 0.0f) {
        float step = m_zoom < 2.0f ? 0.25f : (m_zoom < 8.0f ? 0.5f : 1.0f);
        float oldZoom = m_zoom;

        m_zoom = fnClamp(
            io.MouseWheel > 0.0f ? m_zoom + step : m_zoom - step,
            0.25f,
            64.0f
        );

        float ratio = m_zoom / oldZoom;

        m_panX =
            (m_panX - (mousePos.x - (panelPos.x + panelSize.x * 0.5f))) * ratio +
            (mousePos.x - (panelPos.x + panelSize.x * 0.5f));

        m_panY =
            (m_panY - (mousePos.y - (panelPos.y + panelSize.y * 0.5f))) * ratio +
            (mousePos.y - (panelPos.y + panelSize.y * 0.5f));

        io.MouseWheel = 0.0f;
    }
}

void CanvasPanel::handlePanInput(
    bool inWindow,
    bool spaceHeld,
    bool popupOpen,
    bool imguiCapturing,
    bool drawingMouseDown
) {
    ImGuiIO& io = ImGui::GetIO();

    bool isPanning =
        io.MouseDown[2] ||
        (spaceHeld && io.MouseDown[0]);

    bool isDrawing =
        m_strokeActive &&
        !spaceHeld &&
        !io.MouseDown[2] &&
        drawingMouseDown;

    if (inWindow && isPanning && !isDrawing && !popupOpen && !imguiCapturing) {
        m_panX += io.MouseDelta.x;
        m_panY += io.MouseDelta.y;
    }
}

void CanvasPanel::handleToolInput(
    const ImVec2& mousePos,
    const ImVec2& mouseDelta,
    const ImVec2& canvasMin,
    const ImVec2& canvasMax,
    float originX,
    float originY,
    int canvasW,
    int canvasH,
    bool canvasInputHovered,
    bool canvasWindowHovered,
    bool spaceHeld,
    bool popupOpen,
    bool imguiCapturing,
    bool drawingMouseDown,
    bool drawingMousePressed
) {
    ImGuiIO& io = ImGui::GetIO();

    Tool* tool = m_toolManager->activeTool();
    ToolType activeTool = m_toolManager->activeToolType();

    bool isFreehandTool =
        activeTool == ToolType::Pencil ||
        activeTool == ToolType::Eraser;

    bool isShapeTool =
        activeTool == ToolType::Line ||
        activeTool == ToolType::Rectangle ||
        activeTool == ToolType::Ellipse;

    bool isSelectionTool =
        activeTool == ToolType::Select;

    bool isMoveTool =
        activeTool == ToolType::Move;

    bool isDragOutsideTool =
        isShapeTool ||
        isSelectionTool ||
        isMoveTool;

    bool canStartFromOutsideThenEnter =
        isFreehandTool ||
        isShapeTool ||
        isSelectionTool ||
        isMoveTool;

    auto makeToolEventForActiveTool = [&]() {
        bool clampCoords = !isMoveTool;

        return makeToolEvent(
            mousePos,
            originX,
            originY,
            canvasW,
            canvasH,
            clampCoords
        );
    };

    // Locked or hidden layers accept no pixel edits. Eyedropper reads only and
    // Select may still create marquees (it refuses to lift pixels itself).
    const bool layerEditable = m_document->activeLayerEditable();
    const bool toolModifiesPixels =
        activeTool != ToolType::Eyedropper &&
        activeTool != ToolType::Select;

    bool canDraw =
        !spaceHeld &&
        !io.MouseDown[2] &&
        !popupOpen &&
        !imguiCapturing &&
        (layerEditable || !toolModifiesPixels);

    ImVec2 prevMousePos = {
        mousePos.x - mouseDelta.x,
        mousePos.y - mouseDelta.y
    };

    bool rawInCanvas =
        mousePos.x >= canvasMin.x &&
        mousePos.x <  canvasMax.x &&
        mousePos.y >= canvasMin.y &&
        mousePos.y <  canvasMax.y;

    bool prevRawInCanvas =
        prevMousePos.x >= canvasMin.x &&
        prevMousePos.x <  canvasMax.x &&
        prevMousePos.y >= canvasMin.y &&
        prevMousePos.y <  canvasMax.y;

    bool enteredCanvasThisFrame =
        rawInCanvas &&
        !prevRawInCanvas;

    bool pressedOnCanvas =
        drawingMousePressed &&
        rawInCanvas &&
        canvasInputHovered;

    bool pressedInEmptyCanvasWindow =
        drawingMousePressed &&
        !rawInCanvas &&
        canvasWindowHovered &&
        !ImGui::IsAnyItemActive();

    if (tool &&
        isSelectionTool &&
        pressedInEmptyCanvasWindow) {
        commitSelectionFloatIfNeeded();

        if (m_selection)
            m_selection->clear();

        if (m_tab) {
            m_tab->canvasToolDragArmed =
                canDraw &&
                canStartFromOutsideThenEnter;
        }
    }

    bool canStartFromCanvasClick =
        tool &&
        canDraw &&
        pressedOnCanvas;

    bool canStartMoveFromOutsideCanvas =
        tool &&
        isMoveTool &&
        canDraw &&
        pressedInEmptyCanvasWindow;

    if (drawingMousePressed && m_tab) {
        bool canArm =
            tool &&
            canDraw &&
            canStartFromOutsideThenEnter &&
            pressedInEmptyCanvasWindow;

        m_tab->canvasToolDragArmed = canArm;
    }

    if (!drawingMouseDown || !canDraw) {
        if (m_tab)
            m_tab->canvasToolDragArmed = false;
    }

    bool canStartFromArmedOutsideDrag =
        tool &&
        canDraw &&
        drawingMouseDown &&
        rawInCanvas &&
        m_tab &&
        m_tab->canvasToolDragArmed &&
        !m_strokeActive;

    bool canStartStroke =
        canStartFromCanvasClick ||
        canStartMoveFromOutsideCanvas ||
        canStartFromArmedOutsideDrag;

    bool shouldStopStroke =
        !drawingMouseDown ||
        !canDraw;

    if (tool && m_strokeActive && shouldStopStroke) {
        ToolEvent e = makeToolEventForActiveTool();

        int releaseFrame =
            m_strokeFrameIndex >= 0
                ? m_strokeFrameIndex
                : m_timeline->currentFrame();

        tool->onRelease(*m_document, releaseFrame, e);

        m_strokeActive = false;
        m_strokeFrameIndex = -1;

        if (m_tab)
            m_tab->canvasToolDragArmed = false;
    }

    // ── Ctrl+drag: move selection (or whole canvas) without switching tools ──
    {
        bool ctrlHeld = io.KeyCtrl;

        bool isOverridableTool =
            !isSelectionTool &&
            !isMoveTool;

        // Start ctrl-drag on press — use raw rect test because
        // canvasInputHovered / IsItemHovered can return false when
        // Ctrl is held and ImGui considers the click "consumed".
        bool ctrlPressedInCanvas =
            io.MouseClicked[0] &&
            rawInCanvas;

        if (m_tab && ctrlHeld &&
            isOverridableTool &&
            canDraw &&
            layerEditable &&
            ctrlPressedInCanvas &&
            !m_tab->ctrlDragActive &&
            !m_strokeActive) {

            int px = static_cast<int>(
                std::floor((mousePos.x - originX) / m_zoom));
            int py = static_cast<int>(
                std::floor((mousePos.y - originY) / m_zoom));

            m_timeline->pause();
            m_tab->ctrlDragActive  = true;
            m_tab->ctrlDragLifted  = false;
            m_tab->ctrlDragIsWhole = (!m_selection || m_selection->isEmpty());
            m_tab->ctrlDragLastX   = px;
            m_tab->ctrlDragLastY   = py;

            commitFloatIfNeeded();
            pushCurrentFrameSnapshot();
        }

        // Stop ctrl-drag on mouse release or ctrl release
        if (m_tab && m_tab->ctrlDragActive && (!drawingMouseDown || !ctrlHeld || !canDraw)) {
            // Stamp floating pixels back if we lifted them
            if (m_tab->ctrlDragLifted && m_tab && m_tab->hasFloating) {
                ToolEvent e = makeToolEventForActiveTool();
                int fi = m_timeline->currentFrame();

                if (m_tab->ctrlDragIsWhole) {
                    auto* moveTool = static_cast<MoveTool*>(
                        m_toolManager->getTool(ToolType::Move));
                    if (moveTool)
                        moveTool->stampFloat(*m_document, fi, e);
                }
                else {
                    auto* selTool = static_cast<SelectionTool*>(
                        m_toolManager->getTool(ToolType::Select));
                    if (selTool)
                        selTool->stampFloat(*m_document, fi, e);
                }
            }

            m_tab->ctrlDragActive = false;
            m_tab->ctrlDragLifted = false;
        }

        // Drive ctrl-drag while mouse is held
        if (m_tab && m_tab->ctrlDragActive && drawingMouseDown && ctrlHeld && canDraw) {
            int px = static_cast<int>(
                std::floor((mousePos.x - originX) / m_zoom));
            int py = static_cast<int>(
                std::floor((mousePos.y - originY) / m_zoom));

            int dx = px - m_tab->ctrlDragLastX;
            int dy = py - m_tab->ctrlDragLastY;

            if (dx != 0 || dy != 0) {
                int fi = m_timeline->currentFrame();
                ToolEvent e = makeToolEventForActiveTool();

                if (!m_tab->ctrlDragLifted) {
                    m_tab->ctrlDragLifted = true;

                    if (m_tab->ctrlDragIsWhole) {
                        auto* moveTool = static_cast<MoveTool*>(
                            m_toolManager->getTool(ToolType::Move));
                        if (moveTool) {
                            moveTool->liftFloat(*m_document, fi, e);
                            if (m_tab->hasFloating) {
                                auto& frame = m_document->frame(fi);
                                for (int y = 0; y < canvasH; ++y)
                                    for (int x = 0; x < canvasW; ++x) frame.setPixel(x, y, 0);
                                m_tab->floatCanvasErased = true;
                                m_document->markDirty();
                            }
                        }
                    }
                    else {
                        auto* selTool = static_cast<SelectionTool*>(
                            m_toolManager->getTool(ToolType::Select));
                        if (selTool)
                            selTool->liftFloat(*m_document, fi, e);
                    }
                }

                if (m_tab && m_tab->hasFloating) {
                    m_tab->floatOffsetX += dx;
                    m_tab->floatOffsetY += dy;
                }

                m_tab->ctrlDragLastX = px;
                m_tab->ctrlDragLastY = py;
            }

            return; // don't pass event to the active drawing tool
        }
    }
    // ────────────────────────────────────────────────────────────────────────

    if (!tool || !canDraw || !drawingMouseDown)
        return;

    int fi = m_timeline->currentFrame();

    if (!m_strokeActive) {
        if (!canStartStroke)
            return;

        ToolEvent e = makeToolEventForActiveTool();

        commitFloatIfNeeded();
        pushCurrentFrameSnapshot();

        m_timeline->pause();
        m_strokeActive = true;
        m_strokeFrameIndex = fi;

        if (m_tab)
            m_tab->canvasToolDragArmed = false;

        tool->onPress(*m_document, fi, e);
        return;
    }

    if (isFreehandTool) {
        if (!rawInCanvas)
            return;

        ToolEvent e = makeToolEventForActiveTool();

        if (enteredCanvasThisFrame) {
            tool->onPress(*m_document, fi, e);
        }
        else {
            tool->onDrag(*m_document, fi, e);
        }

        return;
    }

    if (isShapeTool || isSelectionTool) {
        if (rawInCanvas || isDragOutsideTool) {
            ToolEvent e = makeToolEventForActiveTool();
            tool->onDrag(*m_document, fi, e);
        }

        return;
    }

    if (isMoveTool) {
        ToolEvent e = makeToolEventForActiveTool();
        tool->onDrag(*m_document, fi, e);
        return;
    }

    if (rawInCanvas) {
        ToolEvent e = makeToolEventForActiveTool();
        tool->onDrag(*m_document, fi, e);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Cursor / preview helpers
// ─────────────────────────────────────────────────────────────────────────────

void CanvasPanel::drawBrushCursorPreview(
    ImDrawList* dl,
    const ImVec2& mousePos,
    float originX,
    float originY,
    int canvasW,
    int canvasH,
    bool inCanvas,
    bool spaceHeld,
    bool popupOpen
) {
    if (!inCanvas || spaceHeld || popupOpen)
        return;

    ToolType activeTool = m_toolManager->activeToolType();

    bool showCursor =
        activeTool == ToolType::Pencil ||
        activeTool == ToolType::Eraser ||
        activeTool == ToolType::Line ||
        activeTool == ToolType::Rectangle ||
        activeTool == ToolType::Ellipse;

    if (!showCursor)
        return;

    ImGuiIO& io = ImGui::GetIO();

    int bsize = m_toolManager->brushSize();
    int half = bsize / 2;

    int px = static_cast<int>((mousePos.x - originX) / m_zoom);
    int py = static_cast<int>((mousePos.y - originY) / m_zoom);

    if (px < 0) px = 0;
    if (py < 0) py = 0;
    if (px >= canvasW) px = canvasW - 1;
    if (py >= canvasH) py = canvasH - 1;

    float rx0 = originX + (px - half) * m_zoom;
    float ry0 = originY + (py - half) * m_zoom;
    float rx1 = originX + (px - half + bsize) * m_zoom;
    float ry1 = originY + (py - half + bsize) * m_zoom;

    if (activeTool == ToolType::Pencil ||
        activeTool == ToolType::Line ||
        activeTool == ToolType::Rectangle ||
        activeTool == ToolType::Ellipse) {
        Color c =
            (io.MouseDown[1] && !io.MouseDown[0])
                ? m_document->palette().secondaryColor()
                : m_document->palette().primaryColor();

        if (c.a > 0) {
            dl->AddRectFilled(
                {rx0, ry0},
                {rx1, ry1},
                IM_COL32(c.r, c.g, c.b, 255)
            );
        }
    }

    dl->AddRect(
        {rx0 - 1, ry0 - 1},
        {rx1 + 1, ry1 + 1},
        IM_COL32(0, 0, 0, 180),
        0.0f,
        0,
        1.5f
    );

    dl->AddRect(
        {rx0, ry0},
        {rx1, ry1},
        IM_COL32(255, 255, 255, 220),
        0.0f,
        0,
        1.0f
    );
}

void CanvasPanel::handleCursorBehavior(
    bool inWindow,
    bool inCanvas,
    bool canvasWindowHovered,
    bool canvasInputHovered,
    bool spaceHeld,
    bool popupOpen
) {
    ImGuiIO& io = ImGui::GetIO();

    ToolType activeTool = m_toolManager->activeToolType();

    bool brushTool =
        activeTool == ToolType::Pencil ||
        activeTool == ToolType::Eraser;

    bool activelyDrawing =
        inCanvas &&
        brushTool &&
        !spaceHeld &&
        !popupOpen &&
        (io.MouseDown[0] || io.MouseDown[1]);

    if (spaceHeld && inWindow) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
    }
    else if (activelyDrawing) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_None);
    }
    else if (canvasWindowHovered || canvasInputHovered) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Arrow);
    }
}
} // namespace Framenote