#include "retained/Controls.h"
#include "retained/UiContext.h"
#include <iostream>
#include <stdexcept>

using namespace Framenote::Retained;
namespace {
void check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}

class Fixed final:public Widget{
public: Fixed(Size size,std::string id={}):Widget(std::move(id)),size(size){}
    Size size;int pointers=0;
    void onPointer(PointerEvent&)override{++pointers;}
protected:Size onMeasure(Size available)override{return constrained(size,available);}
};

class OverlayLayout final:public Widget{
protected:
    Size onMeasure(Size available)override{for(const auto& c:children())c->measure(available);return available;}
    void onLayout()override{for(const auto& c:children())c->layout(bounds());}
};
}

int main(){int passed=0,failed=0;auto run=[&](const char* name,auto test){try{test();++passed;std::cout<<"PASS "<<name<<'\n';}catch(const std::exception& e){++failed;std::cerr<<"FAIL "<<name<<": "<<e.what()<<'\n';}};
run("persistent tree measures and lays out",[]{
    UiContext ui;auto root=std::make_unique<StackPanel>(Orientation::Vertical,2);auto& a=root->addChild<Fixed>(Size{40,10});auto& b=root->addChild<Fixed>(Size{30,20});ui.setRoot(std::move(root));ui.resize({100,100},2);ui.updateLayout();
    check(a.bounds().y==0&&a.bounds().height==10,"first layout wrong");check(b.bounds().y==12&&b.bounds().height==20,"stack layout wrong");check(ui.displayScale()==2,"DPI scale lost");});
run("pointer capture survives leaving widget",[]{
    UiContext ui;int activations=0;auto root=std::make_unique<StackPanel>();auto& button=root->addChild<Button>("Go",[&]{++activations;});ui.setRoot(std::move(root));ui.resize({100,50},1);ui.updateLayout();
    PointerEvent down{1,PointerType::Mouse,PointerAction::Down,{10,10}};ui.dispatch(down);check(ui.pointerCapture(1)==&button,"capture missing");
    PointerEvent up{1,PointerType::Mouse,PointerAction::Up,{200,200}};ui.dispatch(up);check(!ui.pointerCapture(1)&&activations==0,"outside release activated button");});
run("focus traversal and UTF-8 text input",[]{
    UiContext ui;auto root=std::make_unique<StackPanel>();auto& first=root->addChild<TextField>("");auto& second=root->addChild<TextField>("");ui.setRoot(std::move(root));ui.resize({200,100},1);ui.updateLayout();ui.setFocus(&first);
    TextInputEvent text{"ñ"};ui.dispatch(text);check(first.text()=="ñ","text input failed");KeyEvent back{Key::Backspace,KeyAction::Down};ui.dispatch(back);check(first.text().empty(),"UTF-8 backspace failed");KeyEvent tab{Key::Tab,KeyAction::Down};ui.dispatch(tab);check(ui.focused()==&second,"focus traversal failed");});
run("modal overlays block the root",[]{
    UiContext ui;auto root=std::make_unique<OverlayLayout>();auto& underneath=root->addChild<Fixed>(Size{100,100});ui.setRoot(std::move(root));ui.resize({100,100},1);auto modal=std::make_unique<Widget>("modal");modal->hitTestVisible=false;ui.showOverlay(std::move(modal),true);ui.updateLayout();PointerEvent e{1,PointerType::Mouse,PointerAction::Down,{5,5}};ui.dispatch(e);check(underneath.pointers==0,"modal leaked input");});
run("scrolling invalidates layout and clips painting",[]{
    UiContext ui;auto root=std::make_unique<ScrollView>();auto* scroll=root.get();root->setContent(std::make_unique<Fixed>(Size{100,300}));ui.setRoot(std::move(root));ui.resize({100,80},1);ui.updateLayout();PointerEvent wheel;wheel.action=PointerAction::Wheel;wheel.position={10,10};wheel.wheelY=-40;ui.dispatch(wheel);check(scroll->offset().y==40,"wheel did not scroll");RecordingPainter painter;ui.paint(painter);check(!painter.commands.empty()&&painter.commands.front().type==PaintCommand::Type::PushClip,"scroll view did not clip");});
run("paint invalidation sleeps after rendering",[]{UiContext ui;ui.setRoot(std::make_unique<Widget>());ui.resize({10,10},1);RecordingPainter painter;ui.paint(painter);check(ui.invalidation()==Invalidation::None,"paint remained dirty");ui.root()->invalidate(Invalidation::Paint);check(ui.invalidation()==Invalidation::Paint,"paint invalidation lost");});
std::cout<<passed<<" passed, "<<failed<<" failed\n";return failed?1:0;}
