#include "retained/UiContext.h"
#include <algorithm>

namespace Framenote::Retained {

void UiContext::setRoot(std::unique_ptr<Widget> root) {
    m_capture.clear(); setFocus(nullptr); m_root=std::move(root);
    if(m_root) m_root->attach(this,nullptr);
    invalidate(Invalidation::Layout);
}

Widget& UiContext::showOverlay(std::unique_ptr<Widget> overlay,bool modal) {
    overlay->attach(this,nullptr); m_overlays.push_back({std::move(overlay),modal});
    invalidate(Invalidation::Layout); return *m_overlays.back().widget;
}

void UiContext::closeOverlay(Widget* overlay) {
    auto it=std::find_if(m_overlays.begin(),m_overlays.end(),[&](const Overlay& x){return x.widget.get()==overlay;});
    if(it==m_overlays.end()) return;
    if(m_focused) { Widget* node=m_focused; while(node&&node!=overlay)node=node->parent(); if(node==overlay)setFocus(nullptr); }
    for(auto cap=m_capture.begin();cap!=m_capture.end();) {
        Widget* node=cap->second; bool remove=false;
        while(node){if(node==overlay){remove=true;break;}node=node->parent();}
        if(remove) cap=m_capture.erase(cap); else ++cap;
    }
    m_overlays.erase(it); invalidate(Invalidation::Layout);
}

void UiContext::clearOverlays(){while(!m_overlays.empty())closeOverlay(m_overlays.back().widget.get());}

void UiContext::resize(Size logicalSize,float displayScale) {
    m_size=logicalSize; m_displayScale=std::max(0.25f,displayScale); invalidate(Invalidation::Layout);
}

void UiContext::updateLayout() {
    if(m_invalidation!=Invalidation::Layout) return;
    if(m_root){m_root->measure(m_size);m_root->layout({0,0,m_size.width,m_size.height});}
    for(auto& overlay:m_overlays){overlay.widget->measure(m_size);overlay.widget->layout({0,0,m_size.width,m_size.height});}
    m_invalidation=Invalidation::Paint;
}

void UiContext::paint(Painter& painter) {
    updateLayout(); if(m_invalidation==Invalidation::None) return;
    if(m_root)m_root->paint(painter);
    for(auto& overlay:m_overlays)overlay.widget->paint(painter);
    m_invalidation=Invalidation::None;
}

Widget* UiContext::hitTest(Point point) const {
    for(auto it=m_overlays.rbegin();it!=m_overlays.rend();++it) {
        if(auto* found=it->widget->hitTest(point))return found;
        if(it->modal)return nullptr;
    }
    return m_root?m_root->hitTest(point):nullptr;
}

void UiContext::dispatch(PointerEvent& event) {
    Widget* target=pointerCapture(event.id); if(!target)target=hitTest(event.position);
    if(!target)return;
    if(event.action==PointerAction::Down && target->focusable)setFocus(target);
    for(Widget* handler=target;handler;handler=handler->parent()){
        handler->onPointer(event);
        if(event.requestCapture){capturePointer(event.id,handler);event.requestCapture=false;}
        if(event.releaseCapture){releasePointer(event.id);event.releaseCapture=false;}
        if(event.handled)break;
    }
    if(event.action==PointerAction::Cancel)releasePointer(event.id);
}

void UiContext::dispatch(KeyEvent& event) {
    if(event.action==KeyAction::Down && event.key==Key::Tab){event.handled=focusNext(event.modifiers.shift);return;}
    for(Widget* handler=m_focused;handler&&handler->enabled;handler=handler->parent()){
        handler->onKey(event);if(event.handled)break;
    }
}
void UiContext::dispatch(TextInputEvent& event){if(m_focused&&m_focused->enabled)m_focused->onTextInput(event);}
void UiContext::dispatch(CompositionEvent& event){if(m_focused&&m_focused->enabled)m_focused->onComposition(event);}

bool UiContext::belongsToContext(Widget* widget) const {return widget && widget->context()==this;}
void UiContext::setFocus(Widget* widget) {
    if(widget && (!belongsToContext(widget)||!widget->focusable||!widget->enabled||!widget->visible))return;
    if(widget==m_focused)return;
    if(m_focused)m_focused->onFocusChanged(false);
    m_focused=widget;
    if(m_focused)m_focused->onFocusChanged(true);
    invalidate(Invalidation::Paint);
}

void UiContext::collectFocusable(Widget* widget,std::vector<Widget*>& out) const {
    if(!widget||!widget->visible||!widget->enabled)return;
    if(widget->focusable)out.push_back(widget);
    for(const auto& child:widget->children())collectFocusable(child.get(),out);
}

bool UiContext::focusNext(bool reverse) {
    std::vector<Widget*> items;
    if(!m_overlays.empty()&&m_overlays.back().modal)collectFocusable(m_overlays.back().widget.get(),items);
    else {collectFocusable(m_root.get(),items);for(const auto& x:m_overlays)collectFocusable(x.widget.get(),items);}
    if(items.empty())return false;
    auto it=std::find(items.begin(),items.end(),m_focused);
    std::size_t index=0;
    if(it!=items.end()){
        const auto current=static_cast<std::size_t>(it-items.begin());
        index=reverse?(current+items.size()-1)%items.size():(current+1)%items.size();
    } else if(reverse) index=items.size()-1;
    setFocus(items[index]);return true;
}

void UiContext::capturePointer(std::uint64_t id,Widget* widget){if(belongsToContext(widget))m_capture[id]=widget;}
void UiContext::releasePointer(std::uint64_t id,Widget* widget){auto it=m_capture.find(id);if(it!=m_capture.end()&&(!widget||it->second==widget))m_capture.erase(it);}
Widget* UiContext::pointerCapture(std::uint64_t id) const {auto it=m_capture.find(id);return it==m_capture.end()?nullptr:it->second;}

void UiContext::invalidate(Invalidation kind) {
    if(static_cast<int>(kind)>static_cast<int>(m_invalidation))m_invalidation=kind;
}

} // namespace Framenote::Retained
