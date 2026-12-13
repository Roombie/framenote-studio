#pragma once

#include "retained/Widget.h"
#include <memory>
#include <unordered_map>
#include <vector>

namespace Framenote::Retained {

class UiContext {
public:
    struct Overlay { std::unique_ptr<Widget> widget; bool modal=false; };

    void setRoot(std::unique_ptr<Widget> root);
    Widget* root() const { return m_root.get(); }
    Widget& showOverlay(std::unique_ptr<Widget> overlay,bool modal=false);
    void closeOverlay(Widget* overlay);
    void clearOverlays();

    void resize(Size logicalSize,float displayScale);
    void updateLayout();
    void paint(Painter& painter);
    void dispatch(PointerEvent& event);
    void dispatch(KeyEvent& event);
    void dispatch(TextInputEvent& event);
    void dispatch(CompositionEvent& event);

    void setFocus(Widget* widget);
    Widget* focused() const { return m_focused; }
    bool focusNext(bool reverse=false);
    void capturePointer(std::uint64_t id,Widget* widget);
    void releasePointer(std::uint64_t id,Widget* widget=nullptr);
    Widget* pointerCapture(std::uint64_t id) const;

    void invalidate(Invalidation kind);
    Invalidation invalidation() const { return m_invalidation; }
    Size logicalSize() const { return m_size; }
    float displayScale() const { return m_displayScale; }

private:
    Widget* hitTest(Point point) const;
    void collectFocusable(Widget* widget,std::vector<Widget*>& output) const;
    bool belongsToContext(Widget* widget) const;
    std::unique_ptr<Widget> m_root;
    std::vector<Overlay> m_overlays;
    std::unordered_map<std::uint64_t,Widget*> m_capture;
    Widget* m_focused=nullptr;
    Size m_size;
    float m_displayScale=1;
    Invalidation m_invalidation=Invalidation::Layout;
};

} // namespace Framenote::Retained
