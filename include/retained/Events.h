#pragma once

#include "retained/Geometry.h"
#include <cstdint>
#include <string>

namespace Framenote::Retained {

enum class PointerType { Mouse, Pen, Touch };
enum class PointerAction { Move, Down, Up, Wheel, Cancel };
struct Modifiers { bool shift=false, control=false, alt=false, command=false; };

struct PointerEvent {
    std::uint64_t id=0;
    PointerType type=PointerType::Mouse;
    PointerAction action=PointerAction::Move;
    Point position;
    Point delta;
    float pressure=0;
    float wheelX=0, wheelY=0;
    Modifiers modifiers;
    bool handled=false;
    bool requestCapture=false;
    bool releaseCapture=false;
};

enum class Key {
    Unknown, Tab, Enter, Space, Escape, Backspace, Delete,
    Left, Right, Up, Down, Home, End, A, C, V, X, Z, Y
};
enum class KeyAction { Down, Up };
struct KeyEvent {
    Key key=Key::Unknown;
    KeyAction action=KeyAction::Down;
    Modifiers modifiers;
    bool repeated=false;
    bool handled=false;
};
struct TextInputEvent { std::string utf8; bool handled=false; };
struct CompositionEvent {
    std::string utf8;
    int selectionStart=0;
    int selectionLength=0;
    bool handled=false;
};

} // namespace Framenote::Retained
