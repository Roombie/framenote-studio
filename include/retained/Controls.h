#pragma once

#include "retained/Widget.h"
#include <functional>

namespace Framenote::Retained {

enum class Orientation { Horizontal,Vertical };

class StackPanel : public Widget {
public:
    explicit StackPanel(Orientation orientation=Orientation::Vertical,float gap=0,std::string id={});
    Orientation orientation;
    float gap;
protected:
    Size onMeasure(Size available) override;
    void onLayout() override;
};

class Button : public Widget {
public:
    explicit Button(std::string text={},std::function<void()> activate={},std::string id={});
    std::string text;
    std::function<void()> activated;
    Size minimumSize{80,28};
    void onPointer(PointerEvent&) override;
    void onKey(KeyEvent&) override;
    void onFocusChanged(bool) override { invalidate(Invalidation::Paint); }
protected:
    Size onMeasure(Size available) override;
    void onPaint(Painter&) override;
private:
    bool m_pressed=false;
};

class ScrollView : public Widget {
public:
    explicit ScrollView(std::string id={});
    void setContent(std::unique_ptr<Widget> content);
    Widget* content() const;
    Point offset() const { return m_offset; }
    void setOffset(Point offset);
    void onPointer(PointerEvent&) override;
protected:
    Size onMeasure(Size available) override;
    void onLayout() override;
private:
    Point m_offset;
    Size m_extent;
    Size m_viewport;
};

class TextField : public Widget {
public:
    explicit TextField(std::string text={},std::string id={});
    const std::string& text() const { return m_text; }
    void setText(std::string text);
    const std::string& composition() const { return m_composition; }
    std::function<void(const std::string&)> changed;
    void onPointer(PointerEvent&) override;
    void onKey(KeyEvent&) override;
    void onTextInput(TextInputEvent&) override;
    void onComposition(CompositionEvent&) override;
    void onFocusChanged(bool focused) override;
protected:
    Size onMeasure(Size available) override;
    void onPaint(Painter&) override;
private:
    static void eraseLastCodepoint(std::string& value);
    std::string m_text,m_composition;
    bool m_focused=false;
};

} // namespace Framenote::Retained
