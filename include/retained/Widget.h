#pragma once

#include "retained/Events.h"
#include "retained/Painter.h"
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace Framenote::Retained {
class UiContext;

enum class Invalidation { None=0, Paint=1, Layout=2 };
enum class AccessibilityRole { None,Button,TextField,List,ListItem,Slider,Dialog,Toolbar,Canvas };
struct AccessibilityInfo {
    AccessibilityRole role=AccessibilityRole::None;
    std::string label;
    std::string value;
    bool enabled=true;
};

class Widget {
public:
    explicit Widget(std::string id={});
    virtual ~Widget()=default;
    Widget(const Widget&)=delete;
    Widget& operator=(const Widget&)=delete;

    template<class T,class... Args> T& addChild(Args&&... args) {
        static_assert(std::is_base_of_v<Widget,T>);
        auto child=std::make_unique<T>(std::forward<Args>(args)...);
        T& result=*child; addChild(std::move(child)); return result;
    }
    void addChild(std::unique_ptr<Widget> child);
    std::unique_ptr<Widget> removeChild(Widget* child);
    const std::vector<std::unique_ptr<Widget>>& children() const { return m_children; }
    Widget* parent() const { return m_parent; }

    Size measure(Size available);
    void layout(Rect bounds);
    void paint(Painter& painter);
    Widget* hitTest(Point point);

    virtual void onPointer(PointerEvent&) {}
    virtual void onKey(KeyEvent&) {}
    virtual void onTextInput(TextInputEvent&) {}
    virtual void onComposition(CompositionEvent&) {}
    virtual void onFocusChanged(bool) {}

    void invalidate(Invalidation kind);
    Rect bounds() const { return m_bounds; }
    Size desiredSize() const { return m_desired; }
    const std::string& id() const { return m_id; }
    AccessibilityInfo& accessibility() { return m_accessibility; }
    const AccessibilityInfo& accessibility() const { return m_accessibility; }
    UiContext* context() const { return m_context; }
    bool visible=true, enabled=true, focusable=false, clipToBounds=false, hitTestVisible=true;

protected:
    virtual Size onMeasure(Size available);
    virtual void onLayout();
    virtual void onPaint(Painter&) {}

private:
    friend class UiContext;
    void attach(UiContext* context,Widget* parent);
    std::string m_id;
    Widget* m_parent=nullptr;
    UiContext* m_context=nullptr;
    Rect m_bounds;
    Size m_desired;
    AccessibilityInfo m_accessibility;
    std::vector<std::unique_ptr<Widget>> m_children;
};

} // namespace Framenote::Retained
