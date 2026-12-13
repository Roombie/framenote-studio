#pragma once

#include "retained/Geometry.h"
#include <string>
#include <vector>

namespace Framenote::Retained {

class Painter {
public:
    virtual ~Painter() = default;
    virtual void pushClip(Rect rect)=0;
    virtual void popClip()=0;
    virtual void fillRect(Rect rect,Color color)=0;
    virtual void strokeRect(Rect rect,Color color,float width)=0;
    virtual void drawLine(Point a,Point b,Color color,float width)=0;
    virtual void drawText(Point origin,const std::string& text,Color color)=0;
};

struct PaintCommand {
    enum class Type { PushClip,PopClip,FillRect,StrokeRect,Line,Text } type=Type::FillRect;
    Rect rect; Point a,b; Color color; float width=0; std::string text;
};

class RecordingPainter final : public Painter {
public:
    void pushClip(Rect r) override { PaintCommand x{};x.type=PaintCommand::Type::PushClip;x.rect=r;commands.push_back(x); }
    void popClip() override { PaintCommand x{};x.type=PaintCommand::Type::PopClip;commands.push_back(x); }
    void fillRect(Rect r,Color c) override { PaintCommand x{};x.type=PaintCommand::Type::FillRect;x.rect=r;x.color=c;commands.push_back(x); }
    void strokeRect(Rect r,Color c,float w) override { PaintCommand x{};x.type=PaintCommand::Type::StrokeRect;x.rect=r;x.color=c;x.width=w;commands.push_back(x); }
    void drawLine(Point a,Point b,Color c,float w) override { PaintCommand x{};x.type=PaintCommand::Type::Line;x.a=a;x.b=b;x.color=c;x.width=w;commands.push_back(x); }
    void drawText(Point p,const std::string& t,Color c) override { PaintCommand x{};x.type=PaintCommand::Type::Text;x.a=p;x.text=t;x.color=c;commands.push_back(x); }
    std::vector<PaintCommand> commands;
};

} // namespace Framenote::Retained
