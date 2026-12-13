#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_internal.h>
#include <backends/imgui_impl_sdl3.h>
#include <backends/imgui_impl_sdlrenderer3.h>
#include "core/DocumentTab.h"
#include "tools/SelectionTool.h"
#include "tools/MoveTool.h"
#include "tools/EditorActions.h"
#include "ui/MainWindow.h"
#include "ui/Theme.h"
#include "io/Settings.h"
#include <iostream>
#include <stdexcept>
#include <functional>
#include <filesystem>
using namespace Framenote;
static void check(bool ok,const char* message){ if(!ok)throw std::runtime_error(message); }
int main(int argc, char** argv) {
    if(argc>1) std::filesystem::create_directories(argv[1]);
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER,"dummy");
    if (!SDL_Init(SDL_INIT_VIDEO)) { std::cerr<<SDL_GetError(); return 1; }
    auto* window=SDL_CreateWindow("Regression",1280,800,0);
    auto* renderer=SDL_CreateRenderer(window,"software");
    if(!window || !renderer) { std::cerr<<SDL_GetError(); return 1; }
    int passed=0,failed=0;
    auto run=[&](const char* name,std::function<void()> test){
        try{test();++passed;std::cout<<"PASS "<<name<<'\n';}catch(const std::exception& e){++failed;std::cerr<<"FAIL "<<name<<": "<<e.what()<<'\n';}
    };
    {
        ToolManager tools;
        run("Move tool uses backing stride after shrinking",[&]{
            auto tab=DocumentTab::createBlank(renderer,"move",4,4); tab->document->frame(0).setPixel(0,1,0xFFFF0000);
            tab->document->frame(0).setVisibleSize(2,2);tab->document->setCanvasSize(2,2); tab->selection->resize(2,2);
            ToolEvent e{};e.tab=tab.get();e.selection=tab->selection.get();
            auto* move=static_cast<MoveTool*>(tools.getTool(ToolType::Move));
            move->onPress(*tab->document,0,e); e.canvasX=1; move->onDrag(*tab->document,0,e);move->onRelease(*tab->document,0,e);
            check(tab->document->frame(0).getPixel(1,1)==0xFFFF0000,"Move read wrong row");
            check(tab->document->frame(0).getPixel(0,1)==0,"Move left original pixels");
        });
        run("transforms apply to cel, selection, float, and whole sprite",[&]{
            auto tab=DocumentTab::createBlank(renderer,"xf",6,4); auto& doc=*tab->document;
            doc.frame(0).setPixel(0,0,0xFF000001); doc.frame(0).setPixel(3,2,0xFF000002);
            check(applyTransform(*tab,tools,TransformKind::FlipHorizontal,TransformScope::Auto),"Cel flip refused");
            check(doc.frame(0).getPixel(5,0)==0xFF000001 && doc.frame(0).getPixel(2,2)==0xFF000002,"Cel flip wrong");
            tab->selection->setRect(2,2,1,1);
            applyTransform(*tab,tools,TransformKind::FlipVertical,TransformScope::Auto);
            check(doc.frame(0).getPixel(2,2)==0xFF000002 && tab->selection->isSelected(2,2),"1x1 selection flip must be a no-op");
            tab->selection->clear(); tab->selection->setRect(0,0,6,1);
            applyTransform(*tab,tools,TransformKind::FlipHorizontal,TransformScope::Auto);
            check(doc.frame(0).getPixel(0,0)==0xFF000001 && doc.frame(0).getPixel(2,2)==0xFF000002,"Selection flip leaked outside selection");
            doc.layer(0).locked=true; check(!applyTransform(*tab,tools,TransformKind::Rotate180,TransformScope::Auto),"Locked layer transformed"); doc.layer(0).locked=false;
            tab->selection->clear(); tab->selection->setRect(0,2,4,1);
            ToolEvent e{}; e.tab=tab.get(); e.selection=tab->selection.get();
            auto* select=static_cast<SelectionTool*>(tools.getTool(ToolType::Select));
            select->liftFloat(doc,0,e); check(tab->hasFloating,"Lift failed");
            applyTransform(*tab,tools,TransformKind::Rotate90CW,TransformScope::Auto);
            check(tab->floatW==1 && tab->floatH==4 && tab->floatOffsetX==1 && tab->floatOffsetY==0,"Float rotation did not swap size or recenter");
            commitFloatingPixels(*tab,tools);
            check(tab->selection->count()==4 && tab->selection->bounds().w==1 && doc.frame(0).getPixel(1,2)==0xFF000002,"Float commit must rotate pixels and mask");
            applyTransform(*tab,tools,TransformKind::Rotate90CW,TransformScope::Sprite);
            check(doc.canvasSize().width==4 && doc.canvasSize().height==6 && tab->renderer->canvasW()==4 && tab->selection->width()==4,"Sprite rotation must swap canvas and renderer");
            auto now=History::captureCurrent(doc,*tab->history->nextUndo(),0); auto entry=tab->history->undo(std::move(now)); History::restore(doc,entry);
            check(doc.canvasSize().width==6,"Sprite rotation undo failed");
        });
        run("selection tool shapes and modifiers combine",[&]{
            auto tab=DocumentTab::createBlank(renderer,"sel",8,8); auto& doc=*tab->document;
            auto* select=static_cast<SelectionTool*>(tools.getTool(ToolType::Select));
            ToolEvent e{}; e.tab=tab.get(); e.selection=tab->selection.get(); e.leftDown=true;
            e.selectionShape=SelectionShape::Rectangle; e.canvasX=0; e.canvasY=0; select->onPress(doc,0,e);
            e.canvasX=3; e.canvasY=3; select->onDrag(doc,0,e); select->onRelease(doc,0,e);
            check(tab->selection->count()==16,"Rectangle select failed");
            e.addToSelection=true; e.canvasX=6; e.canvasY=6; select->onPress(doc,0,e); e.canvasX=7; e.canvasY=7; select->onDrag(doc,0,e); select->onRelease(doc,0,e);
            check(tab->selection->count()==20,"Shift add failed");
            e.addToSelection=false; e.altDown=true; e.canvasX=0; e.canvasY=0; select->onPress(doc,0,e); e.canvasX=1; e.canvasY=3; select->onDrag(doc,0,e); select->onRelease(doc,0,e);
            check(tab->selection->count()==12 && !tab->hasFloating,"Alt subtract failed or lifted pixels");
            e.addToSelection=true; e.canvasX=2; e.canvasY=0; select->onPress(doc,0,e); e.canvasX=7; e.canvasY=7; select->onDrag(doc,0,e); select->onRelease(doc,0,e);
            check(tab->selection->count()==12 && tab->selection->isSelected(6,6) && tab->selection->isSelected(2,0),"Shift+Alt intersect failed");
            e.addToSelection=false; e.altDown=false; e.selectionShape=SelectionShape::Ellipse; e.canvasX=0; e.canvasY=0; select->onPress(doc,0,e); e.canvasX=7; e.canvasY=7; select->onDrag(doc,0,e); select->onRelease(doc,0,e);
            check(!tab->selection->isSelected(0,0) && tab->selection->isSelected(3,3),"Ellipse select failed");
            e.selectionShape=SelectionShape::Lasso; e.canvasX=0; e.canvasY=0; select->onPress(doc,0,e);
            e.canvasX=7; e.canvasY=0; select->onDrag(doc,0,e); e.canvasX=0; e.canvasY=7; select->onDrag(doc,0,e); select->onRelease(doc,0,e);
            check(tab->selection->isSelected(1,1) && !tab->selection->isSelected(7,7),"Lasso select failed");
            doc.frame(0).setPixel(4,4,0xFF00FF00); doc.frame(0).setPixel(5,4,0xFF00FF00);
            e.selectionShape=SelectionShape::MagicWand; e.wandTolerance=0; e.wandContiguous=true; e.canvasX=4; e.canvasY=4; select->onPress(doc,0,e); select->onRelease(doc,0,e);
            check(tab->selection->count()==2 && tab->selection->isSelected(5,4),"Magic wand failed");
            invertSelection(*tab,tools); check(tab->selection->count()==62,"Invert failed");
            selectLayerContent(*tab,tools); check(tab->selection->count()==2,"Select layer content failed");
            growSelection(*tab,tools,1); check(tab->selection->count()==8,"Grow failed");
            deselectAll(*tab,tools); check(tab->selection->isEmpty(),"Deselect failed");
        });
        run("Selection tool uses backing stride and commits to original frame",[&]{
            auto tab=DocumentTab::createBlank(renderer,"selection",4,4);tab->document->addFrame();tab->timeline->setFrameCount(2);
            tab->document->frame(0).setPixel(0,1,0xFF0000FF);tab->document->frame(0).setVisibleSize(2,2);tab->document->frame(1).setVisibleSize(2,2);
            tab->document->setCanvasSize(2,2);tab->selection->resize(2,2);tab->selection->setRect(0,1,1,1);
            ToolEvent e{};e.tab=tab.get();e.selection=tab->selection.get();auto* select=static_cast<SelectionTool*>(tools.getTool(ToolType::Select));
            select->liftFloat(*tab->document,0,e);tab->floatOffsetX=1;commitFloatingPixels(*tab,tools);tab->timeline->setCurrentFrame(1);
            check(tab->document->frame(0).getPixel(1,1)==0xFF0000FF && tab->document->frame(1).getPixel(1,1)==0,"Float was lost or moved to different frame");
            check(tab->selection->isSelected(1,1),"Selection mask not translated");
        });
        ImGui::CreateContext();auto& io=ImGui::GetIO();io.IniFilename=nullptr;io.ConfigFlags|=ImGuiConfigFlags_DockingEnable;io.ConfigInputTrickleEventQueue=false;
        Theme::applyDark();ImGui_ImplSDL3_InitForSDLRenderer(window,renderer);ImGui_ImplSDLRenderer3_Init(renderer);
        {
            TabManager tabs(renderer);MainWindow main(&tabs,&tools);tabs.newDocument("UI regression",16,16,8);auto* tab=tabs.activeTab();
            auto frame=[&](std::function<void()> input={}){
                ImGui_ImplSDLRenderer3_NewFrame();ImGui_ImplSDL3_NewFrame();io.DeltaTime=1.0f/60;
                if(input)input();ImGui::NewFrame();main.render();ImGui::Render();
                SDL_SetRenderDrawColor(renderer,20,18,16,255);SDL_RenderClear(renderer);ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(),renderer);SDL_RenderPresent(renderer);
            };
            for(int i=0;i<3;++i)frame();
            auto chord=[&](bool shift,ImGuiKey key){
                frame([&]{io.AddKeyEvent(ImGuiMod_Ctrl,true);io.AddKeyEvent(ImGuiMod_Shift,shift);io.AddKeyEvent(key,true);});
                frame([&]{io.AddKeyEvent(key,false);io.AddKeyEvent(ImGuiMod_Ctrl,false);io.AddKeyEvent(ImGuiMod_Shift,false);});
            };
            run("UI Ctrl+Shift+Z performs redo without undo",[&]{
                auto& f=tab->document->frame(0);tab->history->push(History::captureCel(*tab->document,0));f.setPixel(0,0,0xFFFF0000);
                chord(false,ImGuiKey_Z);check(f.getPixel(0,0)==0,"Ctrl+Z did not undo");
                chord(true,ImGuiKey_Z);check(f.getPixel(0,0)==0xFFFF0000,"Ctrl+Shift+Z undid before redo");
            });
            run("Ellipse shortcut does not toggle onion skin",[&]{
                const bool before=tab->timeline->onionSkinEnabled();frame([&]{io.AddKeyEvent(ImGuiKey_O,true);});frame([&]{io.AddKeyEvent(ImGuiKey_O,false);});
                check(tools.activeToolType()==ToolType::Ellipse && tab->timeline->onionSkinEnabled()==before,"O changes both ellipse and onion skin");
            });
            run("Undo restores structural frame count and focus",[&]{
                tab->history->push(History::captureDocument(*tab->document,0));tab->document->addFrame();tab->timeline->setFrameCount(2);tab->timeline->setCurrentFrame(1);
                chord(false,ImGuiKey_Z);check(tab->document->frameCount()==1 && tab->timeline->frameCount()==1 && tab->timeline->currentFrame()==0,"Structural undo did not synchronize timeline");
                chord(true,ImGuiKey_Z);check(tab->document->frameCount()==2 && tab->timeline->currentFrame()==1,"Structural redo did not restore focused frame");
            });
            run("resize undo/redo synchronizes selection and renderer dimensions",[&]{
                tab->history->push(History::captureDocument(*tab->document,1));
                for(int i=0;i<tab->document->frameCount();++i) tab->document->frame(i).setVisibleSize(8,8);
                tab->document->setCanvasSize(8,8);tab->renderer->resize(8,8);tab->selection->resize(8,8);
                chord(false,ImGuiKey_Z);
                check(tab->selection->width()==16 && tab->renderer->canvasW()==16,"Undo kept stale selection/renderer bounds");
                chord(true,ImGuiKey_Z);
                check(tab->selection->width()==8 && tab->renderer->canvasW()==8,"Redo kept stale selection/renderer bounds");
                chord(false,ImGuiKey_Z);
            });
            run("Ctrl-drag persists across recreated canvas panels",[&]{
                tab->timeline->setCurrentFrame(0);tools.selectTool(ToolType::Pencil);tab->selection->clear();tab->document->frame(0).clear();tab->document->frame(0).setPixel(0,0,0xFF00FF00);
                frame();auto* canvas=ImGui::FindWindowByName("Canvas");check(canvas!=nullptr,"Canvas window missing");
                const float zoom=tab->canvasZoom;const auto region=canvas->WorkRect;
                const float x=region.Min.x+(region.GetWidth()-16*zoom)*0.5f+tab->canvasPanX+zoom*0.5f;
                const float y=region.Min.y+(region.GetHeight()-16*zoom)*0.5f+tab->canvasPanY+zoom*0.5f;
                frame([&]{io.AddMousePosEvent(x,y);});
                frame([&]{io.AddKeyEvent(ImGuiMod_Ctrl,true);io.AddMouseButtonEvent(0,true);});
                check(tab->ctrlDragActive,"Ctrl drag did not start");
                frame([&]{io.AddMousePosEvent(x+zoom,y);});
                check(tab->ctrlDragActive && tab->ctrlDragLifted,"Ctrl drag state was lost on next render");
                frame([&]{io.AddMouseButtonEvent(0,false);io.AddKeyEvent(ImGuiMod_Ctrl,false);});
                check(!tab->hasFloating && tab->document->frame(0).getPixel(1,0)==0xFF00FF00 && tab->document->frame(0).getPixel(0,0)==0,"Ctrl-drag failed to move/stamp/erase");
            });
            run("deleting final timeline cell is safe and undoable",[&]{
                frame(); ImGuiWindow* strip=nullptr;
                for(auto* w:ImGui::GetCurrentContext()->Windows)
                    if(w->Active && std::string(w->Name).find("##FrameStrip")!=std::string::npos) strip=w;
                check(strip!=nullptr,"Timeline strip missing");
                const float x=strip->WorkRect.Min.x+48+ImGui::GetStyle().ItemSpacing.x+24;
                const float y=strip->WorkRect.Min.y+24;
                frame([&]{io.AddMousePosEvent(x,y);});
                frame([&]{io.AddMouseButtonEvent(1,true);});frame([&]{io.AddMouseButtonEvent(1,false);});
                frame(); auto& popups=ImGui::GetCurrentContext()->OpenPopupStack;
                check(!popups.empty() && popups.back().Window,"Frame context popup missing");
                auto* popup=popups.back().Window;
                const float mx=popup->WorkRect.Min.x+20;
                const float my=popup->WorkRect.Min.y+3*(ImGui::GetFontSize()+ImGui::GetStyle().ItemSpacing.y)+ImGui::GetFontSize()/2; // 4th item: Delete
                frame([&]{io.AddMousePosEvent(mx,my);});
                frame([&]{io.AddMouseButtonEvent(0,true);});frame([&]{io.AddMouseButtonEvent(0,false);});
                check(tab->document->frameCount()==1,"Delete action failed");
                chord(false,ImGuiKey_Z);check(tab->document->frameCount()==2,"Frame deletion did not undo");
                chord(true,ImGuiKey_Z);check(tab->document->frameCount()==1,"Frame deletion did not redo");
                chord(false,ImGuiKey_Z);
            });
            run("settings round-trip and clamp",[&]{
                Settings s; s.values().theme="light"; s.values().timelineThumbSize=500; s.values().showPreview=false;
                s.values().customLayouts["Mine"]="[Window][Canvas]\nPos=1,1\n"; s.values().activeLayout="Mine";
                std::string error; std::string text=s.serialize(); Settings back; check(back.parse(text,error),error.c_str());
                check(back.values().theme=="light" && back.values().timelineThumbSize==96 && !back.values().showPreview && back.values().customLayouts.at("Mine").find("Canvas")!=std::string::npos && back.values().activeLayout=="Mine","Settings lost values");
                check(!back.parse("[1,2]",error),"Invalid settings accepted");
                if(argc>1){ auto path=(std::filesystem::path(argv[1])/"settings.json").string(); check(s.saveTo(path,error) && back.loadFrom(path,error),error.c_str()); }
            });
            run("built-in and custom layouts re-dock the panels",[&]{
                frame(); auto* canvas=ImGui::FindWindowByName("Canvas"); check(canvas && canvas->DockId!=0,"Canvas not docked by default layout");
                const std::string saved=tabs.captureLayoutIni(); check(saved.find("Canvas")!=std::string::npos && saved.find("DockSpace")!=std::string::npos,"Layout capture missing docking data");
                tabs.requestBuiltinLayout(TabManager::BuiltinLayout::Animation); frame(); frame();
                auto* preview=ImGui::FindWindowByName("Preview"); check(preview && preview->DockId!=0 && preview->DockId!=canvas->DockId,"Animation layout did not dock preview separately");
                tabs.requestCustomLayout(saved); frame(); frame();
                canvas=ImGui::FindWindowByName("Canvas"); auto* timeline=ImGui::FindWindowByName("Timeline");
                check(canvas && canvas->DockId!=0 && timeline && timeline->DockId!=0 && timeline->DockId!=canvas->DockId,"Custom layout did not restore docking");
                Settings::instance().values().showLayers=false; frame(); check(ImGui::FindWindowByName("Layers")==nullptr || !ImGui::FindWindowByName("Layers")->Active,"Hidden panel still rendered");
                Settings::instance().values().showLayers=true; frame();
            });
            run("frame thumbnails render both themes",[&]{
                tab->timeline->setCurrentFrame(0);tab->document->frame(1).setPixel(8,8,0xFFFF0000);
                frame();check(ImGui::GetDrawData()->TotalVtxCount>0,"No UI draw data");
                if(argc>1){auto* surface=SDL_RenderReadPixels(renderer,nullptr);check(surface!=nullptr,"Cannot read render pixels");SDL_SaveBMP(surface,(std::filesystem::path(argv[1])/"editor-dark.bmp").string().c_str());SDL_DestroySurface(surface);}
                Theme::applyLight();frame();
                if(argc>1){auto* surface=SDL_RenderReadPixels(renderer,nullptr);SDL_SaveBMP(surface,(std::filesystem::path(argv[1])/"editor-light.bmp").string().c_str());SDL_DestroySurface(surface);}
            });
        } // All tab renderer resources released before SDL shutdown.
        ImGui_ImplSDLRenderer3_Shutdown();ImGui_ImplSDL3_Shutdown();ImGui::DestroyContext();
    }
    SDL_DestroyRenderer(renderer);SDL_DestroyWindow(window);SDL_Quit();
    std::cout<<passed<<" passed, "<<failed<<" failed\n";return failed?1:0;
}
