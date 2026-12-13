#pragma once
#include "tools/ToolManager.h"
#include "core/Selection.h"

#include <vector>

namespace Framenote {

// Marquee tool with rectangle, ellipse, lasso, and magic wand shapes.
// Modifiers at press time choose how the shape combines with the existing
// selection: Shift adds, Alt (or the right button) subtracts, Shift+Alt
// intersects. Clicking inside the selection moves its pixels instead.
class SelectionTool : public Tool {
public:
    ToolType    type() const override { return ToolType::Select; }
    const char* name() const override { return "Select"; }

    void onPress  (Document& doc, int frameIndex, const ToolEvent& e) override;
    void onDrag   (Document& doc, int frameIndex, const ToolEvent& e) override;
    void onRelease(Document& doc, int frameIndex, const ToolEvent& e) override;

    void commitFloat(Document& doc, int frameIndex, const ToolEvent& e);
    void deselect(const ToolEvent& e);

    void liftFloat (Document& doc, int frameIndex, const ToolEvent& e);
    void stampFloat(Document& doc, int frameIndex, const ToolEvent& e);

    // Preview state
    bool isSelecting() const { return m_mode == Mode::Selecting; }
    bool isMoving()    const { return m_mode == Mode::Moving; }

    int startX() const { return m_startX; }
    int startY() const { return m_startY; }
    int endX()   const { return m_endX; }
    int endY()   const { return m_endY; }

    SelectionShape   activeShape()   const { return m_shape; }
    SelectionCombine activeCombine() const { return m_combine; }
    const std::vector<int>& lassoPoints() const { return m_lassoPoints; }

    static SelectionCombine combineFromEvent(const ToolEvent& e);

private:
    enum class Mode {
        Idle,
        PendingSelecting,
        Selecting,
        Moving
    };

    void applyShape(const ToolEvent& e);

    Mode m_mode      = Mode::Idle;
    int  m_startX    = 0;
    int  m_startY    = 0;
    int  m_endX      = 0;
    int  m_endY      = 0;
    int  m_dragLastX = 0;
    int  m_dragLastY = 0;
    SelectionShape   m_shape   = SelectionShape::Rectangle;
    SelectionCombine m_combine = SelectionCombine::Replace;
    std::vector<int> m_lassoPoints;
};

} // namespace Framenote
