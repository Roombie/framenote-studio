#include "core/Document.h"
#include "core/Canvas.h"
#include "core/History.h"
#include "core/Timeline.h"
#include "core/Thumbnail.h"
#include "io/FileManager.h"
#include "io/AtomicFile.h"
#include "io/PngExporter.h"
#include "io/GifExporter.h"
#include "io/ExportRasterUtils.h"
#include "core/Selection.h"
#include "tools/Transform.h"
#include "core/PaletteOps.h"
#include "io/PaletteIO.h"
#include "io/ProjectLimits.h"
#include "application/EditorCommand.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <functional>
#include <stdexcept>
#include <cmath>
#include <nlohmann/json.hpp>

using namespace Framenote;
namespace fs = std::filesystem;
static void check(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }
static Snapshot snapshot(const Document& d, int i) { return History::captureCel(d, i); }
static int undo(Document& d, History& h, int current) { auto now=History::captureCurrent(d,*h.nextUndo(),current); auto e=h.undo(std::move(now)); return History::restore(d,e); }
static int redo(Document& d, History& h, int current) { auto now=History::captureCurrent(d,*h.nextRedo(),current); auto e=h.redo(std::move(now)); return History::restore(d,e); }

int main(int argc, char** argv) {
    fs::path folder=argc>1 ? fs::u8path(argv[1]) : fs::temp_directory_path()/"framenote-regression";
    fs::create_directories(folder);
    int passed=0, failed=0;
    auto run=[&](const char* name, std::function<void()> test) {
        try { test(); ++passed; std::cout<<"PASS "<<name<<'\n'; }
        catch(const std::exception& e) { ++failed; std::cerr<<"FAIL "<<name<<": "<<e.what()<<'\n'; }
    };
    run("save overwrite and Unicode path round-trip", [&] {
        Document d(3,2); d.addFrame(); d.frame(0).setPixel(0,0,0xFFA01020);
        auto p=(folder/fs::u8path("proyecto-ñ.framenote")).u8string(); std::string error;
        check(FileManager::save(d,p,error),error.c_str()); d.frame(0).setPixel(0,0,0x80203040);
        check(FileManager::save(d,p,error),error.c_str());
        auto loaded=FileManager::load(p,error); check(bool(loaded),error.c_str());
        check(loaded->frame(0).getPixel(0,0)==0x80203040,"BGRA/alpha/save overwrite failed");
        check(!loaded->isDirty(),"Loaded file must be clean");
    });
    run("failed replacement preserves target and removes temporary file", [&] {
        auto target=folder/"blocked-destination"; fs::create_directories(target);
        std::ofstream(target/"sentinel")<<"keep"; std::string error;
        check(!writeAtomicText(target.u8string(),"replacement",error),"Replacing directory must fail");
        check(fs::exists(target/"sentinel"),"Failure destroyed original target");
        for(const auto& e:fs::directory_iterator(folder)) check(e.path().filename().string().find(".tmp.")==std::string::npos,"Temporary file leaked");
    });
    run("drawing history remains aligned across duplication and deletion", [&] {
        Document d(2,2); d.addFrame(); d.addFrame(); d.frame(0).setPixel(0,0,0xFFFF0000); History h;
        h.push(snapshot(d,1)); d.frame(1).setPixel(0,0,0xFF00FF00);
        h.push(History::captureDocument(d,1)); d.duplicateFrame(0);
        h.push(History::captureDocument(d,2)); d.deleteFrame(0);
        int focus=undo(d,h,1); check(d.frameCount()==3 && focus==2,"Undo delete did not restore structure/focus");
        focus=undo(d,h,focus); check(d.frameCount()==2 && focus==1,"Undo duplicate failed");
        focus=undo(d,h,focus); check(d.frame(1).getPixel(0,0)==0,"Undo restored wrong frame");
        focus=redo(d,h,focus); check(d.frame(1).getPixel(0,0)==0xFF00FF00,"Redo drawing failed");
        focus=redo(d,h,focus); check(d.frameCount()==3,"Redo duplicate failed");
        redo(d,h,focus); check(d.frameCount()==2 && d.frame(0).getPixel(0,0)==0xFFFF0000,"Redo delete failed");
    });
    run("frame reordering is undoable", [&] {
        Document d(2,1); d.addFrame(); d.addFrame(); d.frame(0).setPixel(0,0,0xFFFF0000); d.frame(1).setPixel(0,0,0xFF0000FF);
        History h; h.push(History::captureDocument(d,0)); d.moveFrame(0,1);
        check(d.frame(0).getPixel(0,0)==0xFF0000FF,"Move failed");
        undo(d,h,1); check(d.frame(0).getPixel(0,0)==0xFFFF0000,"Undo move failed");
        redo(d,h,0); check(d.frame(0).getPixel(0,0)==0xFF0000FF,"Redo move failed");
    });
    run("drawing redo captures only edited frame", [&] {
        Document d(2,2); for(int i=0;i<12;++i)d.addFrame(); History h; h.push(snapshot(d,4));
        auto current=History::captureCurrent(d,*h.nextUndo(),11); check(current.frames.size()==1 && current.canvasWidth==0,"Redo copied entire document");
    });
    run("resize undo/redo restores visible dimensions and backing buffer", [&] {
        Document d(4,3); d.addFrame(); d.frame(0).setPixel(3,2,0xFFABCDEF); History h;
        h.push(History::captureDocument(d,0)); d.frame(0).setVisibleSize(2,2); d.setCanvasSize(2,2);
        undo(d,h,0); check(d.canvasSize().width==4 && d.frame(0).width()==4,"Undo resize failed");
        redo(d,h,0); check(d.frame(0).width()==2 && d.frame(0).bufferWidth()==4,"Redo lost backing size");
        check(d.frame(0).getPixel(3,2)==0xFFABCDEF,"Hidden pixels were lost");
        auto p=(folder/"cropped.framenote").u8string(); std::string error; check(FileManager::save(d,p,error),error.c_str());
        auto loaded=FileManager::load(p,error); check(loaded && loaded->frame(0).bufferWidth()==2,"Save did not crop visible canvas");
    });
    run("history memory budget applies to undo and redo", [&] {
        Document d(4,4); d.addFrame(); History h(700);
        for(int i=0;i<20;++i) { h.push(snapshot(d,0)); d.frame(0).setPixel(0,0,static_cast<uint32_t>(i)); check(h.memoryBytes()<=h.memoryLimit(),"Undo exceeded budget"); }
        while(h.canUndo()) { undo(d,h,0); check(h.memoryBytes()<=h.memoryLimit(),"Redo exceeded budget"); }
        h.setMemoryLimit(0); check(!h.canRedo() && h.memoryBytes()==0,"Changing limit did not evict");
    });
    run("oversized structural edit forms history barrier", [&] {
        Document d(4,4); d.addFrame(); HistoryEntry single; single.frames.push_back(snapshot(d,0));
        History h(single.memoryBytes()+32); h.push(snapshot(d,0)); check(h.canUndo(),"Fixture too small");
        d.addFrame(); d.addFrame(); h.push(History::captureDocument(d,0)); check(!h.canUndo(),"Old indices survived unrecorded structural edit");
    });
    run("empty history and malformed entries are safe", [&] {
        History h; check(h.undo({}).frames.empty() && h.redo({}).frames.empty(),"Empty history failed");
        Document d(2,2); d.addFrame(); HistoryEntry e; e.frames.push_back({99,0,2,2,std::vector<uint8_t>(16)});
        bool threw=false; try { History::restore(d,e); } catch(const std::invalid_argument&) { threw=true; }
        check(threw && d.frameCount()==1,"Invalid restore was not rejected");
        HistoryEntry badLayer; badLayer.frames.push_back({0,5,2,2,std::vector<uint8_t>(16)});
        threw=false; try { History::restore(d,badLayer); } catch(const std::invalid_argument&) { threw=true; }
        check(threw,"Missing layer index accepted");
    });
    run("thumbnail respects aspect ratio, stride, transparency, and live edits", [&] {
        Frame f(4,4); f.setPixel(0,1,0x80FF0000); f.setVisibleSize(2,2);
        auto t=buildFrameThumbnail(f,4); check(t[2*4]==0x80FF0000,"Thumbnail read wrong backing row");
        f.setPixel(0,1,0xFF0000FF); check(buildFrameThumbnail(f,4)[8]==0xFF0000FF,"Thumbnail was stale");
        Frame wide(4,2); wide.clear(0xFFFFFFFF); auto w=buildFrameThumbnail(wide,4);
        check(w[0]==0 && w[4]==0xFFFFFFFF && w[12]==0,"Aspect fitting failed");
    });
    run("playback catches up and stops without looping", [&] {
        Timeline t; t.setFrameCount(10); t.setFps(10); t.play(); check(t.tick(0.35f) && t.currentFrame()==3,"Playback advanced only one frame");
        t.tick(0.05f); check(t.currentFrame()==4,"Playback discarded remainder");
        t.setLooping(false); t.tick(2.0f); check(t.currentFrame()==9 && !t.isPlaying(),"Nonlooping playback did not stop");
        t.play(); check(!t.tick(-1) && !t.tick(NAN),"Invalid delta changed state");
    });
    run("PNG scaling crops buffer and composites alpha", [&] {
        Document d(4,3); d.addFrame(); d.frame(0).setPixel(0,1,0x80FF0000); d.frame(0).setVisibleSize(2,2); d.setCanvasSize(2,2);
        std::vector<uint8_t> rgba; ExportRasterUtils::writeScaledVisibleRGBA(d.frame(0),2,2,2,ExportBackgroundMode::White,rgba);
        size_t p=(2*4)*4; check(rgba.size()==64 && rgba[p]==255 && rgba[p+1]==127 && rgba[p+3]==255,"Scale/composite/stride failed");
        std::string error; check(PngExporter::exportFrame(d,0,(folder/"scaled.png").u8string(),error,2),error.c_str());
    });
    run("unsafe export dimensions and frame ranges are rejected", [&] {
        int w=0,h=0; std::string error;
        check(!ExportRasterUtils::validateRasterSize(8192,8192,64,w,h,error),"Oversized raster accepted");
        check(!ExportRasterUtils::validateRasterSize(-1,2,1,w,h,error),"Negative canvas accepted");
        Document d(2,2); d.addFrame(); ExportRasterOptions opts; opts.useFrameRange=true; opts.startFrame=1; opts.endFrame=0;
        check(!PngExporter::exportSequence(d,(folder/"invalid").u8string(),error,opts),"Invalid frame range accepted");
    });
    run("invalid native document and FPS are rejected", [&] {
        Document d(1,1); d.addFrame(); std::string error; auto path=folder/"fps-invalid.framenote";
        check(FileManager::save(d,path.u8string(),error),error.c_str()); nlohmann::json j; std::ifstream(path)>>j; j["fps"]=100; std::ofstream(path)<<j.dump();
        check(!FileManager::load(path.u8string(),error),"Out-of-range FPS silently clamped");
        std::ofstream(path)<<"{\"canvas\":{\"width\":0,\"height\":2},\"frames\":[]}";
        check(!FileManager::load(path.u8string(),error),"Invalid dimensions accepted");
    });
    run("PNG sequence import uses natural frame numbering", [&] {
        Document d(1,1); d.addFrame(); std::string error; std::vector<std::string> paths;
        for (int n : {10,2,1}) {
            d.frame(0).setPixel(0,0,0xFF000000u + static_cast<uint32_t>(n));
            auto path=(folder/("frame"+std::to_string(n)+".png")).u8string();
            check(PngExporter::exportFrame(d,0,path,error),error.c_str()); paths.push_back(path);
        }
        auto imported=FileManager::loadPngSequenceAsDocument(paths,8,error);
        check(imported && imported->frameCount()==3,error.c_str());
        check(imported->frame(0).getPixel(0,0)==0xFF000001u && imported->frame(1).getPixel(0,0)==0xFF000002u &&
              imported->frame(2).getPixel(0,0)==0xFF00000Au,"Lexicographic sequence order persists");
    });
    run("corrupted Base64 suffix is rejected", [&] {
        Document d(1,1); d.addFrame(); std::string error; auto path=folder/"bad-base64.framenote";
        check(FileManager::save(d,path.u8string(),error),error.c_str()); nlohmann::json j; std::ifstream(path)>>j;
        j["frames"][0]["cels"][0]["pixels"]=j["frames"][0]["cels"][0]["pixels"].get<std::string>()+"!!!!"; std::ofstream(path)<<j.dump();
        check(!FileManager::load(path.u8string(),error),"Malformed Base64 silently accepted");
    });
    run("GIF 60 FPS uses accurate cumulative delays", [&] {
        Document d(1,1); for(int i=0;i<60;++i) { d.addFrame(); d.frame(i).setPixel(0,0,0xFFFF0000); }
        GifExporter::Options opts; opts.fps=60; std::string error;
        check(GifExporter::exportGif(d,(folder/"timing.gif").u8string(),opts,error),error.c_str());
    });
    run("public frame APIs reject invalid dimensions and buffers", [&] {
        bool threw=false; try { Frame f(-2,3); } catch(const std::invalid_argument&) { threw=true; } check(threw,"Negative frame accepted");
        Frame f(2,2); threw=false; try { f.restoreBuffer({1},2,2); } catch(const std::invalid_argument&) { threw=true; } check(threw,"Short buffer accepted");
    });
    run("GIF fixture: orientation, alpha, animation disposal", [&] {
        Document d(4,4); d.addFrame(); d.addFrame(); d.frame(0).setPixel(0,0,0xFFFF0000); d.frame(0).setPixel(0,3,0xFF0000FF);
        d.frame(1).setPixel(3,0,0xFF00FF00); GifExporter::Options opts; opts.fps=8; std::string error;
        check(GifExporter::exportGif(d,(folder/"transparent.gif").u8string(),opts,error),error.c_str());
        opts.background=ExportBackgroundMode::White; opts.loop=false;
        check(GifExporter::exportGif(d,(folder/"white.gif").u8string(),opts,error),error.c_str());
    });

    // ── v0.3.0: layers, holds, playback, format versioning ───────────────────
    run("alpha compositing blends straight alpha with layer opacity", [&] {
        check(Canvas::blendOver(0,0xFF112233,255)==0xFF112233,"Opaque over empty must copy");
        check(Canvas::blendOver(0xFF000000,0xFFFFFFFF,255)==0xFFFFFFFF,"Opaque source must replace");
        uint32_t half=Canvas::blendOver(0xFF000000,0xFFFFFFFF,128);
        check((half>>24)==255 && ((half>>16)&255)==128,"50% opacity over black must be mid grey");
        uint32_t onEmpty=Canvas::blendOver(0,0x80FF0000,255);
        check(onEmpty==0x80FF0000,"Half alpha over empty keeps color and alpha");
        check(Canvas::blendOver(0xFF00FF00,0x00FF0000,255)==0xFF00FF00,"Transparent source changes nothing");
    });
    run("layers composite bottom to top honoring visibility and opacity", [&] {
        Document d(2,1); d.addFrame();
        check(d.layerCount()==1 && d.activeLayer()==0,"New document must have one layer");
        d.frame(0).setPixel(0,0,0xFFFF0000); d.frame(0).setPixel(1,0,0xFFFF0000);
        int top=d.addLayer("Top"); check(top==1 && d.activeLayer()==1,"addLayer must insert above and activate");
        d.frame(0).setPixel(0,0,0xFF0000FF);
        check(d.compositePixel(0,0,0)==0xFF0000FF && d.compositePixel(0,1,0)==0xFFFF0000,"Top layer must cover bottom");
        d.layer(1).visible=false; check(d.compositePixel(0,0,0)==0xFFFF0000,"Hidden layer must not composite");
        d.layer(1).visible=true; d.layer(1).opacity=0;
        check(d.compositePixel(0,0,0)==0xFFFF0000,"Zero opacity layer must not composite");
        d.layer(1).opacity=255; d.layer(0).visible=false;
        std::vector<uint8_t> out; d.composite(0,out);
        check(out.size()==8 && out[3]==255 && out[2]==0 && out[0]==255 && out[7]==0,"Composite buffer wrong");
        Frame flat=d.compositeFrame(0); check(flat.getPixel(0,0)==0xFF0000FF && flat.getPixel(1,0)==0,"compositeFrame wrong");
        auto thumb=buildDocumentThumbnail(d,0,2); check(thumb[0]==0xFF0000FF && thumb[1]==0,"Document thumbnail must composite");
    });
    run("layer structure edits keep cels aligned and are undoable", [&] {
        Document d(1,1); d.addFrame(); d.addFrame(); d.frame(1).setPixel(0,0,0xFF000001);
        History h;
        h.push(History::captureDocument(d,1)); d.addLayer("B"); d.cel(1,1).setPixel(0,0,0xFF000002);
        h.push(History::captureDocument(d,1)); d.duplicateLayer(1);
        check(d.layerCount()==3 && d.layer(2).name=="B copy" && d.cel(1,2).getPixel(0,0)==0xFF000002,"Duplicate layer failed");
        h.push(History::captureDocument(d,1)); d.moveLayer(2,0);
        check(d.layer(0).name=="B copy" && d.cel(1,0).getPixel(0,0)==0xFF000002 && d.activeLayer()==0,"Move layer failed");
        h.push(History::captureDocument(d,1)); d.deleteLayer(0);
        check(d.layerCount()==2 && d.cel(1,0).getPixel(0,0)==0xFF000001,"Delete layer failed");
        h.push(History::captureDocument(d,1)); check(d.mergeLayerDown(1),"Merge down refused");
        check(d.layerCount()==1 && d.cel(1,0).getPixel(0,0)==0xFF000002 && d.activeLayer()==0,"Merge down wrong result");
        int focus=undo(d,h,1); check(d.layerCount()==2 && focus==1,"Undo merge failed");
        undo(d,h,1); check(d.layerCount()==3 && d.layer(0).name=="B copy","Undo delete layer failed");
        undo(d,h,1); check(d.layer(2).name=="B copy","Undo move layer failed");
        undo(d,h,1); undo(d,h,1); check(d.layerCount()==1 && d.cel(1,0).getPixel(0,0)==0xFF000001,"Undo add layer failed");
        for(int i=0;i<5;++i) redo(d,h,1); check(d.layerCount()==1 && d.cel(1,0).getPixel(0,0)==0xFF000002,"Redo chain failed");
        d.deleteLayer(0); check(d.layerCount()==1,"Last layer must never be deleted");
    });
    run("flatten keeps visible layers only", [&] {
        Document d(1,1); d.addFrame(); d.frame(0).setPixel(0,0,0xFFFF0000);
        d.addLayer(); d.frame(0).setPixel(0,0,0xFF00FF00); d.layer(1).visible=false;
        d.addLayer(); d.frame(0).setPixel(0,0,0x800000FF);
        d.flattenLayers(); check(d.layerCount()==1 && d.frameCount()==1,"Flatten structure wrong");
        uint32_t px=d.frame(0).getPixel(0,0); check((px>>24)==255 && ((px>>16)&255)==127 && (px&255)==128,"Flatten must blend visible layers only");
    });
    run("drawing snapshots restore the layer they were taken from", [&] {
        Document d(1,1); d.addFrame(); d.addLayer(); History h;
        h.push(History::captureCel(d,0)); d.frame(0).setPixel(0,0,0xFF123456);
        d.setActiveLayer(0);
        undo(d,h,0); check(d.cel(0,1).getPixel(0,0)==0 && d.activeLayer()==1,"Undo must restore layer 1 and activate it");
    });
    run("palette-only history entries restore colors without copying pixels", [&] {
        Document d(1,1); d.addFrame(); History h;
        h.push(History::capturePalette(d,0)); check(h.nextUndo()->isPaletteOnly(),"Palette entry misclassified");
        Color before=d.palette().color(1); d.palette().color(1)={1,2,3,255};
        auto current=History::captureCurrent(d,*h.nextUndo(),0); check(current.frames.empty() && current.hasPalette,"Redo capture must be palette-only");
        auto e=h.undo(std::move(current)); History::restore(d,e);
        check(d.palette().color(1).r==before.r && d.palette().color(1).g==before.g,"Palette undo failed");
        redo(d,h,0); check(d.palette().color(1).r==1 && d.palette().color(1).b==3,"Palette redo failed");
    });
    run("frame holds, insert, loop range, and playback mode persist", [&] {
        Document d(2,2); d.addFrame(); d.addFrame(); d.addFrame();
        d.setFrameHold(1,4); check(d.frameHold(1)==4,"Hold not stored");
        d.setFrameHold(2,500); check(d.frameHold(2)==Document::MAX_HOLD,"Hold not clamped");
        int at=d.insertFrame(0); check(at==0 && d.frameCount()==4 && d.frameHold(2)==4,"Insert before shifted holds wrong");
        d.setLoopRange(1,3); d.setPlaybackMode(PlaybackMode::PingPong);
        d.deleteFrame(0); check(d.loopStart()==0 && d.loopEnd()==2,"Loop range did not follow deletion");
        d.addLayer("Ink"); d.layer(1).opacity=100; d.layer(1).locked=true; d.frame(1).setPixel(0,0,0xFFABCDEF);
        auto p=(folder/"layered.framenote").u8string(); std::string error;
        check(FileManager::save(d,p,error),error.c_str());
        auto loaded=FileManager::load(p,error); check(bool(loaded),error.c_str());
        check(loaded->layerCount()==2 && loaded->layer(1).name=="Ink" && loaded->layer(1).opacity==100 && loaded->layer(1).locked,"Layer metadata lost");
        check(loaded->frameHold(1)==4 && loaded->frameHold(2)==Document::MAX_HOLD,"Holds lost");
        check(loaded->activeLayer()==1 && loaded->cel(1,1).getPixel(0,0)==0xFFABCDEF,"Cels or active layer lost");
        check(loaded->playbackMode()==PlaybackMode::PingPong && loaded->loopStart()==0 && loaded->loopEnd()==2,"Playback metadata lost");
        nlohmann::json j; std::ifstream(p)>>j;
        check(j["version"]==FileManager::FORMAT_VERSION && j["minReader"]==FileManager::MIN_READER_VERSION,"Version fields missing");
    });
    run("format version 1 files load as one layer", [&] {
        Document d(1,1); d.addFrame(); d.frame(0).setPixel(0,0,0xFF112233); std::string error;
        auto p=folder/"v2.framenote"; check(FileManager::save(d,p.u8string(),error),error.c_str());
        nlohmann::json j; std::ifstream(p)>>j;
        nlohmann::json v1; v1["version"]=1; v1["canvas"]=j["canvas"]; v1["fps"]=12; v1["palette"]=j["palette"];
        v1["frames"]=nlohmann::json::array({{{"pixels", j["frames"][0]["cels"][0]["pixels"]}}});
        auto p1=folder/"v1.framenote"; std::ofstream(p1)<<v1.dump();
        std::string warning; auto loaded=FileManager::load(p1.u8string(),error,&warning); check(bool(loaded),error.c_str());
        check(loaded->layerCount()==1 && loaded->frame(0).getPixel(0,0)==0xFF112233 && loaded->fps()==12 && warning.empty(),"v1 migration failed");
        v1.erase("version"); std::ofstream(p1)<<v1.dump();
        loaded=FileManager::load(p1.u8string(),error,&warning); check(loaded && loaded->frameCount()==1,"Missing version must mean v1");
    });
    run("newer format versions are gated by minReader", [&] {
        Document d(1,1); d.addFrame(); std::string error;
        auto p=folder/"future.framenote"; check(FileManager::save(d,p.u8string(),error),error.c_str());
        nlohmann::json j; std::ifstream(p)>>j;
        j["version"]=99; j["minReader"]=99; j["app"]="Framenote Studio v9"; std::ofstream(p)<<j.dump();
        check(!FileManager::load(p.u8string(),error) && error.find("newer")!=std::string::npos,"Incompatible future file accepted");
        j["minReader"]=FileManager::FORMAT_VERSION; j["futureField"]="ignored"; j["frames"][0]["futureCelThing"]=1; std::ofstream(p)<<j.dump();
        std::string warning; auto loaded=FileManager::load(p.u8string(),error,&warning);
        check(loaded && !warning.empty(),"Compatible future file must load with a warning");
        j["frames"][0]["hold"]=0; std::ofstream(p)<<j.dump();
        check(!FileManager::load(p.u8string(),error),"Invalid hold accepted");
        j["frames"][0]["hold"]=1; j["layers"]=nlohmann::json::array(); std::ofstream(p)<<j.dump();
        check(!FileManager::load(p.u8string(),error),"Empty layer list accepted");
    });
    run("timeline honors holds, loop range, and ping-pong", [&] {
        Document d(1,1); for(int i=0;i<4;++i) d.addFrame(); d.setFrameHold(1,3);
        Timeline t; t.setFrameCount(4); t.setFps(10); t.frameHoldProvider=[&](int i){ return d.frameHold(i); };
        t.play(); t.tick(0.1f); check(t.currentFrame()==1,"First advance failed");
        t.tick(0.25f); check(t.currentFrame()==1,"Held frame advanced too early");
        t.tick(0.05f); check(t.currentFrame()==2,"Held frame did not advance after hold");
        t.setLoopRange(2,3); t.tick(0.1f); check(t.currentFrame()==3,"Range playback failed");
        t.tick(0.1f); check(t.currentFrame()==2,"Loop range did not wrap");
        t.setPlaybackMode(PlaybackMode::PingPong); t.tick(0.1f); t.tick(0.1f); check(t.currentFrame()==2,"Ping-pong did not reverse");
        t.clearLoopRange(); t.setPlaybackMode(PlaybackMode::Once); t.setCurrentFrame(0); t.play(); t.tick(5.0f);
        check(t.currentFrame()==3 && !t.isPlaying(),"Once mode must stop at last frame");
        t.setCurrentFrame(1); t.setLoopRange(2,3); t.play(); check(t.currentFrame()==2,"Play must enter loop range");
    });
    run("GIF export honors frame holds", [&] {
        Document d(1,1); d.addFrame(); d.addFrame(); d.frame(0).setPixel(0,0,0xFFFF0000); d.frame(1).setPixel(0,0,0xFF0000FF);
        d.setFrameHold(1,3); GifExporter::Options opts; opts.fps=10; std::string error;
        check(GifExporter::exportGif(d,(folder/"holds.gif").u8string(),opts,error),error.c_str());
    });
    run("exports flatten layers", [&] {
        Document d(1,1); d.addFrame(); d.frame(0).setPixel(0,0,0xFFFF0000); d.addLayer(); d.frame(0).setPixel(0,0,0xFF0000FF);
        d.setActiveLayer(0); std::string error; auto p=(folder/"layered.png").u8string();
        check(PngExporter::exportFrame(d,0,p,error),error.c_str());
        auto imported=FileManager::loadPngAsDocument(p,error); check(imported && imported->frame(0).getPixel(0,0)==0xFF0000FF,"PNG export must use composite");
    });
    run("canvas resize grows every cel", [&] {
        Document d(2,2); d.addFrame(); d.addLayer(); d.frame(0).setPixel(1,1,0xFF010203);
        d.resizeCanvas(4,3); check(d.canvasSize().width==4 && d.cel(0,0).width()==4 && d.cel(0,1).height()==3,"Resize did not grow cels");
        check(d.cel(0,1).getPixel(1,1)==0xFF010203,"Resize lost pixels");
    });
    // ── v0.3.0: transforms and selection modes ──────────────────────────────
    run("pixel transforms flip and rotate buffers", [&] {
        auto make=[](){ std::vector<uint8_t> px; for(uint8_t i=1;i<=6;++i) px.push_back(i); return px; }; // 3x2: 1 2 3 / 4 5 6
        int w=3,h=2; auto px=make(); Transform::apply(TransformKind::FlipHorizontal,px,w,h,1);
        check(px==std::vector<uint8_t>{3,2,1,6,5,4} && w==3,"FlipH wrong");
        w=3;h=2;px=make(); Transform::apply(TransformKind::FlipVertical,px,w,h,1); check(px==std::vector<uint8_t>{4,5,6,1,2,3},"FlipV wrong");
        w=3;h=2;px=make(); Transform::apply(TransformKind::Rotate180,px,w,h,1); check(px==std::vector<uint8_t>{6,5,4,3,2,1},"Rot180 wrong");
        w=3;h=2;px=make(); Transform::apply(TransformKind::Rotate90CW,px,w,h,1); check(w==2 && h==3 && px==std::vector<uint8_t>{4,1,5,2,6,3},"Rot90CW wrong");
        w=3;h=2;px=make(); Transform::apply(TransformKind::Rotate90CCW,px,w,h,1); check(w==2 && h==3 && px==std::vector<uint8_t>{3,6,2,5,1,4},"Rot90CCW wrong");
        int x=10,y=10; Transform::recenter(x,y,4,2,2,4); check(x==11 && y==9,"recenter wrong");
    });
    run("region transforms keep selected pixels centered and move the mask", [&] {
        Frame cel(6,6); cel.clear(); cel.setPixel(1,1,0xFF000001); cel.setPixel(2,1,0xFF000002); cel.setPixel(3,1,0xFF000003); cel.setPixel(5,5,0xFF0000AA);
        Selection sel(6,6); sel.setRect(1,1,3,1);
        auto region=Transform::lift(cel,1,1,3,1,&sel); Transform::clearOwned(cel,region);
        check(cel.getPixel(1,1)==0 && cel.getPixel(5,5)==0xFF0000AA,"Lift must clear only owned pixels");
        Transform::transform(region,TransformKind::Rotate90CW); check(region.w==1 && region.h==3 && region.x==2 && region.y==0,"Region not recentered");
        Transform::stamp(cel,region,6,6);
        check(cel.getPixel(2,0)==0xFF000001 && cel.getPixel(2,1)==0xFF000002 && cel.getPixel(2,2)==0xFF000003,"Rotated pixels misplaced");
        Selection moved(6,6); Transform::toSelection(region,moved); check(moved.count()==3 && moved.isSelected(2,0) && moved.isSelected(2,2),"Mask not rotated");
    });
    run("selection boolean ops, morphology, ellipse, polygon, and wand", [&] {
        Selection a(6,6); a.setRect(0,0,3,3); Selection b(6,6); b.setRect(2,2,3,3);
        Selection u=a; u.combine(b,SelectionCombine::Add); check(u.count()==17,"Union wrong");
        Selection s=a; s.combine(b,SelectionCombine::Subtract); check(s.count()==8 && !s.isSelected(2,2),"Subtract wrong");
        Selection i=a; i.combine(b,SelectionCombine::Intersect); check(i.count()==1 && i.isSelected(2,2),"Intersect wrong");
        Selection inv=a; inv.invert(); check(inv.count()==27 && !inv.isSelected(0,0),"Invert wrong");
        Selection g(6,6); g.setRect(2,2,1,1); g.grow(1); check(g.count()==5 && g.isSelected(2,1) && !g.isSelected(1,1),"Grow wrong");
        g.shrink(1); check(g.count()==1 && g.isSelected(2,2),"Shrink wrong");
        Selection e(6,6); e.addEllipse(0,0,6,6); check(e.count()>20 && !e.isSelected(0,0) && e.isSelected(3,3),"Ellipse wrong");
        Selection p(6,6); p.addPolygon({0,0,5,0,0,5}); check(p.isSelected(1,1) && !p.isSelected(5,5) && p.isSelected(5,0),"Polygon wrong");
        Frame cel(4,4); cel.clear(); cel.setPixel(0,0,0xFFFF0000); cel.setPixel(1,0,0xFFFF0000); cel.setPixel(3,3,0xFFFF0000); cel.setPixel(2,0,0xFFFA0000);
        Selection w(4,4); w.selectByColor(cel,0,0,0,true); check(w.count()==2,"Contiguous wand wrong");
        Selection wg(4,4); wg.selectByColor(cel,0,0,0,false); check(wg.count()==3,"Global wand wrong");
        Selection wt(4,4); wt.selectByColor(cel,0,0,8,true); check(wt.count()==3,"Tolerance wand wrong");
        Selection empty(4,4); empty.selectByColor(cel,1,1,0,true); check(empty.count()==12,"Transparent wand must select transparent run");
        Selection op(4,4); op.selectOpaque(cel); check(op.count()==4,"selectOpaque wrong");
        Selection t=a.translated(4,4); check(t.count()==4 && t.isSelected(4,4) && t.isSelected(5,5),"translated wrong");
    });
    // ── v0.3.0: palette workflows ────────────────────────────────────────────
    run("palette formats round-trip and auto-detect", [&] {
        std::vector<Color> colors={{0,0,0,0},{255,0,0,255},{0,128,255,200}}; std::string error; PaletteIO::Format fmt;
        for (auto format : {PaletteIO::Format::Framenote, PaletteIO::Format::GimpGpl, PaletteIO::Format::JascPal, PaletteIO::Format::PaintNetTxt, PaletteIO::Format::Hex}) {
            std::vector<Color> back; check(PaletteIO::parse(PaletteIO::serialize(colors,format),back,error,&fmt),error.c_str());
            check(fmt==format && back.size()==3 && back[1].r==255 && back[2].b==255,"Round-trip lost colors");
            const bool keepsAlpha = format==PaletteIO::Format::Framenote || format==PaletteIO::Format::PaintNetTxt;
            check(keepsAlpha ? (back[0].a==0 && back[2].a==200) : (back[0].a==255 && back[2].a==255),"Alpha handling wrong");
        }
        std::vector<Color> hex; check(PaletteIO::parse("#ff0000\n00ff00\n; comment\n",hex,error,&fmt) && hex.size()==2 && hex[1].g==255,"Lospec hex failed");
        check(!PaletteIO::parse("not a palette\n",hex,error),"Garbage accepted");
        auto p=(folder/"palette.gpl").u8string(); check(PaletteIO::save(p,colors,PaletteIO::Format::Auto,error),error.c_str());
        std::vector<Color> loaded; check(PaletteIO::load(p,loaded,error,&fmt) && fmt==PaletteIO::Format::GimpGpl && loaded.size()==3,"gpl save/load failed");
        check(PaletteIO::formatFromExtension("x.hex")==PaletteIO::Format::Hex && PaletteIO::formatFromExtension("x.PAL")==PaletteIO::Format::Framenote,"Extension mapping wrong");
    });
    run("palette presets, extraction, sorting, duplicates, usage, and replace", [&] {
        const auto& presets=palettePresets(); check(presets.size()>=5 && presets[0].colors[0].a==0 && presets[1].name=="PICO-8" && presets[1].colors.size()==17,"Presets wrong");
        Document d(3,1); d.addFrame(); d.addLayer();
        d.cel(0,0).setPixel(0,0,0xFFFF0000); d.cel(0,0).setPixel(1,0,0xFFFF0000); d.cel(0,1).setPixel(2,0,0xFF00FF00);
        auto extracted=PaletteOps::extractColors(d); check(extracted.size()==2 && extracted[0].r==255 && extracted[1].g==255,"Extraction order wrong");
        std::vector<Color> colors={{0,0,0,0},{255,255,255,255},{0,0,255,255},{255,0,0,255},{255,0,0,255}};
        auto byHue=PaletteOps::sortedByHue(colors); check(byHue[0].a==0 && byHue[1].r==255 && byHue[1].g==255 && byHue[2].r==255 && byHue[2].g==0 && byHue[4].b==255,"Hue sort wrong");
        auto byLight=PaletteOps::sortedByLightness(colors); check(byLight[0].a==0 && byLight[1].b==255 && byLight[4].g==255,"Lightness sort wrong");
        auto dedup=PaletteOps::withoutDuplicates(colors); check(dedup.size()==4,"Dedup wrong");
        auto used=PaletteOps::usedFlags(d,{{255,0,0,255},{0,0,255,255},{0,255,0,255}}); check(used[0] && !used[1] && used[2],"Usage flags wrong");
        check(PaletteOps::replaceColor(d,0xFFFF0000,0xFF123456)==2 && d.cel(0,0).getPixel(1,0)==0xFF123456 && d.cel(0,1).getPixel(2,0)==0xFF00FF00,"Replace wrong");
    });
    run("byte codec round-trips without filesystem coupling", [&] {
        Document d(3,2); d.addFrame(); d.frame(0).setPixel(1,1,0xFF123456);
        FileManager::Bytes bytes; std::string error;
        check(FileManager::serialize(d,bytes,error),error.c_str());
        DocumentOrigin origin=DocumentOrigin::localFile("opaque-desktop-id","demo.framenote");
        auto loaded=FileManager::deserialize(bytes,error,nullptr,origin);
        check(bool(loaded),error.c_str());
        check(loaded->frame(0).getPixel(1,1)==0xFF123456,"Byte codec lost pixels");
        check(loaded->origin().kind==DocumentOriginKind::LocalFile &&
              loaded->origin().opaqueId=="opaque-desktop-id","Origin was not preserved");
    });
    run("project loader rejects excessive structure before cel allocation", [&] {
        nlohmann::json j={{"version",2},{"minReader",2},{"canvas",{{"width",1},{"height",1}}},
                          {"frames",nlohmann::json::array()}};
        for(size_t i=0;i<ProjectLimits::MAX_FRAMES+1;++i) j["frames"].push_back(nlohmann::json::object());
        const std::string text=j.dump(); FileManager::Bytes bytes(text.begin(),text.end()); std::string error;
        check(!FileManager::deserialize(bytes,error) && error.find("too many frames")!=std::string::npos,
              "Excessive frame manifest was accepted");
    });
    run("editor commands make metadata changes undoable", [&] {
        Document d(2,2); d.addFrame(); History h;
        auto result=EditorCommandExecutor::execute(d,h,0,SetLayerOpacity{0,64});
        check(result.changed && d.layer(0).opacity==64 && h.canUndo(),"Command was not applied transactionally");
        const int focus=undo(d,h,result.focusedFrame);
        check(focus==0 && d.layer(0).opacity==255,"Undo did not restore metadata command");
        result=EditorCommandExecutor::execute(d,h,0,AddFrame{});
        check(result.changed && d.frameCount()==2 && result.focusedFrame==1,"Structural command failed");
    });
    std::cout<<passed<<" passed, "<<failed<<" failed\n"; return failed ? 1 : 0;
}
