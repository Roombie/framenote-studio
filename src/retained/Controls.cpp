#include "retained/Controls.h"
#include "retained/UiContext.h"
#include <algorithm>

namespace Framenote::Retained {

StackPanel::StackPanel(Orientation o,float g,std::string id):Widget(std::move(id)),orientation(o),gap(g){}
Size StackPanel::onMeasure(Size available) {
    Size result; bool first=true;
    for(const auto& child:children()){
        Size s=child->measure(available);
        if(orientation==Orientation::Vertical){result.width=std::max(result.width,s.width);result.height+=s.height;if(!first)result.height+=gap;}
        else{result.height=std::max(result.height,s.height);result.width+=s.width;if(!first)result.width+=gap;}
        first=false;
    }
    return constrained(result,available);
}
void StackPanel::onLayout(){
    float cursor=orientation==Orientation::Vertical?bounds().y:bounds().x;
    for(const auto& child:children()){
        const Size s=child->desiredSize();
        if(orientation==Orientation::Vertical){child->layout({bounds().x,cursor,bounds().width,s.height});cursor+=s.height+gap;}
        else{child->layout({cursor,bounds().y,s.width,bounds().height});cursor+=s.width+gap;}
    }
}

Button::Button(std::string label,std::function<void()> fn,std::string id)
    :Widget(std::move(id)),text(std::move(label)),activated(std::move(fn)){focusable=true;accessibility().role=AccessibilityRole::Button;accessibility().label=text;}
Size Button::onMeasure(Size available){return constrained(minimumSize,available);}
void Button::onPointer(PointerEvent& e){
    if(e.action==PointerAction::Down){m_pressed=true;e.requestCapture=true;e.handled=true;invalidate(Invalidation::Paint);}
    else if(e.action==PointerAction::Up){const bool fire=m_pressed&&bounds().contains(e.position);m_pressed=false;e.releaseCapture=true;e.handled=true;invalidate(Invalidation::Paint);if(fire&&activated)activated();}
    else if(e.action==PointerAction::Cancel){m_pressed=false;e.releaseCapture=true;invalidate(Invalidation::Paint);}
}
void Button::onKey(KeyEvent& e){if(e.action==KeyAction::Down&&(e.key==Key::Enter||e.key==Key::Space)){e.handled=true;if(activated)activated();}}
void Button::onPaint(Painter& p){
    const bool focused=context()&&context()->focused()==this;
    p.fillRect(bounds(),m_pressed?Color{62,82,112,255}:Color{48,52,62,255});
    p.strokeRect(bounds(),focused?Color{120,190,255,255}:Color{84,90,104,255},focused?2.0f:1.0f);
    p.drawText({bounds().x+8,bounds().y+7},text,{240,240,244,255});
}

ScrollView::ScrollView(std::string id):Widget(std::move(id)){clipToBounds=true;}
void ScrollView::setContent(std::unique_ptr<Widget> value){while(content())removeChild(content());addChild(std::move(value));}
Widget* ScrollView::content() const{return children().empty()?nullptr:children().front().get();}
Size ScrollView::onMeasure(Size available){
    m_viewport=available;
    if(auto* c=content())m_extent=c->measure({std::max(available.width,100000.0f),std::max(available.height,100000.0f)});
    else m_extent={};
    return available;
}
void ScrollView::onLayout(){
    m_viewport={bounds().width,bounds().height};setOffset(m_offset);
    if(auto* c=content())c->layout({bounds().x-m_offset.x,bounds().y-m_offset.y,std::max(bounds().width,m_extent.width),std::max(bounds().height,m_extent.height)});
}
void ScrollView::setOffset(Point value){
    value.x=std::clamp(value.x,0.0f,std::max(0.0f,m_extent.width-m_viewport.width));
    value.y=std::clamp(value.y,0.0f,std::max(0.0f,m_extent.height-m_viewport.height));
    if(value.x==m_offset.x&&value.y==m_offset.y)return;
    m_offset=value;
    invalidate(Invalidation::Layout);
}
void ScrollView::onPointer(PointerEvent& e){if(e.action==PointerAction::Wheel){setOffset({m_offset.x-e.wheelX,m_offset.y-e.wheelY});e.handled=true;}}

TextField::TextField(std::string value,std::string id):Widget(std::move(id)),m_text(std::move(value)){focusable=true;accessibility().role=AccessibilityRole::TextField;accessibility().value=m_text;}
void TextField::setText(std::string value){if(value==m_text)return;m_text=std::move(value);accessibility().value=m_text;invalidate(Invalidation::Paint);if(changed)changed(m_text);}
Size TextField::onMeasure(Size available){return constrained({160,28},available);}
void TextField::onPointer(PointerEvent& e){if(e.action==PointerAction::Down){e.handled=true;}}
void TextField::eraseLastCodepoint(std::string& value){if(value.empty())return;std::size_t i=value.size()-1;while(i>0&&(static_cast<unsigned char>(value[i])&0xC0)==0x80)--i;value.erase(i);}
void TextField::onKey(KeyEvent& e){if(e.action==KeyAction::Down&&e.key==Key::Backspace){auto value=m_text;eraseLastCodepoint(value);setText(std::move(value));e.handled=true;}}
void TextField::onTextInput(TextInputEvent& e){if(e.utf8.empty())return;m_text+=e.utf8;accessibility().value=m_text;m_composition.clear();e.handled=true;invalidate(Invalidation::Paint);if(changed)changed(m_text);}
void TextField::onComposition(CompositionEvent& e){m_composition=e.utf8;e.handled=true;invalidate(Invalidation::Paint);}
void TextField::onFocusChanged(bool value){m_focused=value;if(!value)m_composition.clear();invalidate(Invalidation::Paint);}
void TextField::onPaint(Painter& p){p.fillRect(bounds(),{28,30,36,255});p.strokeRect(bounds(),m_focused?Color{120,190,255,255}:Color{74,78,88,255},m_focused?2.0f:1.0f);p.drawText({bounds().x+6,bounds().y+7},m_text+m_composition,{240,240,244,255});}

} // namespace Framenote::Retained
