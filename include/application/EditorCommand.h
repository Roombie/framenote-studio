#pragma once

#include <string>
#include <variant>

namespace Framenote {

class Document;
class History;

struct AddFrame { int before = -1; };
struct DuplicateFrame { int frame = -1; };
struct DeleteFrame { int frame = -1; };
struct MoveFrame { int from = -1; int to = -1; };
struct SetFrameHold { int frame = -1; int hold = 1; };
struct AddLayer { std::string name; int at = -1; };
struct DuplicateLayer { int layer = -1; };
struct DeleteLayer { int layer = -1; };
struct MoveLayer { int from = -1; int to = -1; };
struct SetLayerVisibility { int layer = -1; bool visible = true; };
struct SetLayerLocked { int layer = -1; bool locked = false; };
struct SetLayerOpacity { int layer = -1; int opacity = 255; };
struct RenameLayer { int layer = -1; std::string name; };

using EditorCommand = std::variant<
    AddFrame, DuplicateFrame, DeleteFrame, MoveFrame, SetFrameHold,
    AddLayer, DuplicateLayer, DeleteLayer, MoveLayer,
    SetLayerVisibility, SetLayerLocked, SetLayerOpacity, RenameLayer>;

struct CommandResult {
    bool changed = false;
    int focusedFrame = 0;
    std::string error;
};

// The mutation gateway used by built-in UI today and future plugins later.
// Each successful command records one undoable transaction.
class EditorCommandExecutor {
public:
    static CommandResult execute(Document& document, History& history,
                                 int focusedFrame, const EditorCommand& command);
};

} // namespace Framenote
