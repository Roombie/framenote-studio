#include "application/EditorCommand.h"

#include "core/Document.h"
#include "core/History.h"

#include <algorithm>
#include <type_traits>

namespace Framenote {

namespace {

template <typename T> struct alwaysFalse : std::false_type {};

bool validFrame(const Document& doc, int frame) {
    return frame >= 0 && frame < doc.frameCount();
}

bool validLayer(const Document& doc, int layer) {
    return layer >= 0 && layer < doc.layerCount();
}

} // namespace

CommandResult EditorCommandExecutor::execute(Document& doc, History& history,
                                             int focusedFrame,
                                             const EditorCommand& command) {
    CommandResult result;
    result.focusedFrame = std::clamp(focusedFrame, 0, std::max(0, doc.frameCount() - 1));

    bool valid = true;
    std::visit([&](const auto& value) {
        using T = std::decay_t<decltype(value)>;
        if constexpr (std::is_same_v<T, DuplicateFrame> || std::is_same_v<T, DeleteFrame> ||
                      std::is_same_v<T, SetFrameHold>) valid = validFrame(doc, value.frame);
        else if constexpr (std::is_same_v<T, MoveFrame>)
            valid = validFrame(doc, value.from) && validFrame(doc, value.to) && value.from != value.to;
        else if constexpr (std::is_same_v<T, DuplicateLayer> || std::is_same_v<T, DeleteLayer> ||
                           std::is_same_v<T, SetLayerVisibility> ||
                           std::is_same_v<T, SetLayerLocked> ||
                           std::is_same_v<T, SetLayerOpacity> ||
                           std::is_same_v<T, RenameLayer>) valid = validLayer(doc, value.layer);
        else if constexpr (std::is_same_v<T, MoveLayer>)
            valid = validLayer(doc, value.from) && validLayer(doc, value.to) && value.from != value.to;
    }, command);

    if (!valid) {
        result.error = "Command target is out of range";
        return result;
    }

    HistoryEntry before = History::captureDocument(doc, result.focusedFrame);
    bool changed = true;

    std::visit([&](const auto& value) {
        using T = std::decay_t<decltype(value)>;
        if constexpr (std::is_same_v<T, AddFrame>) {
            const int at = value.before < 0 ? doc.frameCount() : value.before;
            result.focusedFrame = doc.insertFrame(at);
        } else if constexpr (std::is_same_v<T, DuplicateFrame>) {
            doc.duplicateFrame(value.frame);
            result.focusedFrame = value.frame + 1;
        } else if constexpr (std::is_same_v<T, DeleteFrame>) {
            if (doc.frameCount() == 1) { changed = false; return; }
            doc.deleteFrame(value.frame);
            result.focusedFrame = std::min(value.frame, doc.frameCount() - 1);
        } else if constexpr (std::is_same_v<T, MoveFrame>) {
            doc.moveFrame(value.from, value.to);
            result.focusedFrame = value.to;
        } else if constexpr (std::is_same_v<T, SetFrameHold>) {
            const int old = doc.frameHold(value.frame);
            doc.setFrameHold(value.frame, value.hold);
            changed = old != doc.frameHold(value.frame);
        } else if constexpr (std::is_same_v<T, AddLayer>) {
            doc.addLayer(value.name, value.at);
        } else if constexpr (std::is_same_v<T, DuplicateLayer>) {
            doc.duplicateLayer(value.layer);
        } else if constexpr (std::is_same_v<T, DeleteLayer>) {
            if (doc.layerCount() == 1) { changed = false; return; }
            doc.deleteLayer(value.layer);
        } else if constexpr (std::is_same_v<T, MoveLayer>) {
            doc.moveLayer(value.from, value.to);
        } else if constexpr (std::is_same_v<T, SetLayerVisibility>) {
            changed = doc.layer(value.layer).visible != value.visible;
            doc.layer(value.layer).visible = value.visible;
            if (changed) doc.markDirty();
        } else if constexpr (std::is_same_v<T, SetLayerLocked>) {
            changed = doc.layer(value.layer).locked != value.locked;
            doc.layer(value.layer).locked = value.locked;
            if (changed) doc.markDirty();
        } else if constexpr (std::is_same_v<T, SetLayerOpacity>) {
            const auto opacity = static_cast<std::uint8_t>(std::clamp(value.opacity, 0, 255));
            changed = doc.layer(value.layer).opacity != opacity;
            doc.layer(value.layer).opacity = opacity;
            if (changed) doc.markDirty();
        } else if constexpr (std::is_same_v<T, RenameLayer>) {
            changed = !value.name.empty() && doc.layer(value.layer).name != value.name;
            if (changed) { doc.layer(value.layer).name = value.name; doc.markDirty(); }
        } else {
            static_assert(alwaysFalse<T>::value, "Unhandled editor command");
        }
    }, command);

    if (changed) history.push(std::move(before));
    result.changed = changed;
    return result;
}

} // namespace Framenote
