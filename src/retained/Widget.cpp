#include "retained/Widget.h"
#include "retained/UiContext.h"
#include <algorithm>

namespace Framenote::Retained {

Widget::Widget(std::string id):m_id(std::move(id)) {}

void Widget::attach(UiContext* context,Widget* parent) {
    m_context=context; m_parent=parent;
    for(auto& child:m_children) child->attach(context,this);
}

void Widget::addChild(std::unique_ptr<Widget> child) {
    if(!child) return;
    child->attach(m_context,this); m_children.push_back(std::move(child));
    invalidate(Invalidation::Layout);
}

std::unique_ptr<Widget> Widget::removeChild(Widget* child) {
    auto it=std::find_if(m_children.begin(),m_children.end(),[&](const auto& p){return p.get()==child;});
    if(it==m_children.end()) return {};
    auto result=std::move(*it); m_children.erase(it); result->attach(nullptr,nullptr);
    invalidate(Invalidation::Layout); return result;
}

Size Widget::onMeasure(Size available) {
    Size result;
    for(auto& child:m_children) {
        const Size size=child->measure(available);
        result.width=std::max(result.width,size.width);
        result.height=std::max(result.height,size.height);
    }
    return constrained(result,available);
}

Size Widget::measure(Size available) {
    if(!visible) return m_desired={};
    return m_desired=onMeasure(available);
}

void Widget::layout(Rect bounds) {
    m_bounds=bounds; onLayout();
}

void Widget::onLayout() { for(auto& child:m_children) child->layout(m_bounds); }

void Widget::paint(Painter& painter) {
    if(!visible) return;
    if(clipToBounds) painter.pushClip(m_bounds);
    onPaint(painter);
    for(auto& child:m_children) child->paint(painter);
    if(clipToBounds) painter.popClip();
}

Widget* Widget::hitTest(Point point) {
    if(!visible || !enabled || !hitTestVisible || !m_bounds.contains(point)) return nullptr;
    for(auto it=m_children.rbegin();it!=m_children.rend();++it)
        if(auto* found=(*it)->hitTest(point)) return found;
    return this;
}

void Widget::invalidate(Invalidation kind) {
    if(m_context) m_context->invalidate(kind);
}

} // namespace Framenote::Retained
