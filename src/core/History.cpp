#include "core/History.h"
#include "core/Document.h"
#include <algorithm>
#include <stdexcept>
#include <utility>

namespace Framenote {

size_t HistoryEntry::memoryBytes() const {
    size_t total = sizeof(HistoryEntry) + frames.capacity() * sizeof(Snapshot);
    for (const auto& frame : frames) total += frame.pixels.capacity();
    total += layers.capacity() * sizeof(Layer) + holds.capacity() * sizeof(int);
    total += palette.capacity() * sizeof(Color);
    return total;
}

size_t History::memoryBytes() const {
    size_t total = 0;
    for (const auto& entry : m_undoStack) total += entry.memoryBytes();
    for (const auto& entry : m_redoStack) total += entry.memoryBytes();
    return total;
}

void History::push(Snapshot snapshot) {
    HistoryEntry entry;
    entry.frames.push_back(std::move(snapshot));
    push(std::move(entry));
}

void History::push(HistoryEntry entry) {
    m_redoStack.clear();
    // An unrecordable edit is a history barrier: older index-based entries
    // must never be applied across an unrecorded insertion/deletion/resize.
    if (entry.memoryBytes() > m_memoryLimit) { clear(); return; }
    m_undoStack.push_back(std::move(entry));
    trim();
}

const HistoryEntry* History::nextUndo() const {
    return canUndo() ? &m_undoStack.back() : nullptr;
}

const HistoryEntry* History::nextRedo() const {
    return canRedo() ? &m_redoStack.back() : nullptr;
}

HistoryEntry History::undo(HistoryEntry current) {
    if (!canUndo()) return {};
    HistoryEntry previous = std::move(m_undoStack.back());
    m_undoStack.pop_back();
    m_redoStack.push_back(std::move(current));
    trim();
    return previous;
}

HistoryEntry History::redo(HistoryEntry current) {
    if (!canRedo()) return {};
    HistoryEntry next = std::move(m_redoStack.back());
    m_redoStack.pop_back();
    m_undoStack.push_back(std::move(current));
    trim();
    return next;
}

void History::clear() { m_undoStack.clear(); m_redoStack.clear(); }

void History::setMemoryLimit(size_t bytes) { m_memoryLimit = bytes; trim(); }

void History::trim() {
    while (m_undoStack.size() > MAX_STEPS) m_undoStack.erase(m_undoStack.begin());
    while (memoryBytes() > m_memoryLimit) {
        // Preserve the nearest undo/redo steps; farthest steps can be evicted.
        if (!m_undoStack.empty()) m_undoStack.erase(m_undoStack.begin());
        else if (!m_redoStack.empty()) m_redoStack.erase(m_redoStack.begin());
        else break;
    }
}

Snapshot History::captureCel(const Document& doc, int frameIndex) {
    return captureCel(doc, frameIndex, doc.activeLayer());
}

Snapshot History::captureCel(const Document& doc, int frameIndex, int layerIndex) {
    const auto& cel = doc.cel(frameIndex, layerIndex);
    return {frameIndex, layerIndex, cel.bufferWidth(), cel.bufferHeight(), cel.pixels()};
}

static std::vector<Color> paletteColors(const Document& doc) {
    std::vector<Color> colors;
    colors.reserve(static_cast<size_t>(doc.palette().size()));
    for (int i = 0; i < doc.palette().size(); ++i) colors.push_back(doc.palette().color(i));
    return colors;
}

HistoryEntry History::captureDocument(const Document& doc, int current) {
    HistoryEntry entry;
    entry.canvasWidth = doc.canvasSize().width;
    entry.canvasHeight = doc.canvasSize().height;
    entry.currentFrame = current;
    entry.activeLayer = doc.activeLayer();
    entry.layers.reserve(static_cast<size_t>(doc.layerCount()));
    for (int l = 0; l < doc.layerCount(); ++l) entry.layers.push_back(doc.layer(l));
    entry.holds.reserve(static_cast<size_t>(doc.frameCount()));
    entry.frames.reserve(static_cast<size_t>(doc.frameCount()) * doc.layerCount());
    for (int f = 0; f < doc.frameCount(); ++f) {
        entry.holds.push_back(doc.frameHold(f));
        for (int l = 0; l < doc.layerCount(); ++l) entry.frames.push_back(captureCel(doc, f, l));
    }
    entry.hasPalette = true;
    entry.palette = paletteColors(doc);
    return entry;
}

HistoryEntry History::capturePalette(const Document& doc, int current) {
    HistoryEntry entry;
    entry.currentFrame = current;
    entry.activeLayer = doc.activeLayer();
    entry.hasPalette = true;
    entry.palette = paletteColors(doc);
    return entry;
}

HistoryEntry History::captureCurrent(const Document& doc, const HistoryEntry& target,
                                     int current) {
    if (target.isFull()) return captureDocument(doc, current);
    if (target.isPaletteOnly()) return capturePalette(doc, current);
    HistoryEntry entry;
    entry.currentFrame = current;
    entry.activeLayer = doc.activeLayer();
    for (const auto& frame : target.frames) {
        if (frame.frameIndex < 0 || frame.frameIndex >= doc.frameCount() ||
            frame.layerIndex < 0 || frame.layerIndex >= doc.layerCount())
            throw std::invalid_argument("History entry references a missing cel");
        entry.frames.push_back(captureCel(doc, frame.frameIndex, frame.layerIndex));
    }
    return entry;
}

int History::restore(Document& doc, HistoryEntry& entry) {
    const bool full = entry.isFull();
    const int layerCount = full ? static_cast<int>(entry.layers.size()) : doc.layerCount();
    if (full && (entry.canvasHeight <= 0 || entry.frames.empty() || entry.layers.empty() ||
                 entry.holds.empty() ||
                 entry.frames.size() != entry.holds.size() * entry.layers.size()))
        throw std::invalid_argument("Invalid document history entry");
    for (size_t i = 0; i < entry.frames.size(); ++i) {
        const auto& frame = entry.frames[i];
        const int expectedFrame = full ? static_cast<int>(i) / layerCount : frame.frameIndex;
        const int expectedLayer = full ? static_cast<int>(i) % layerCount : frame.layerIndex;
        if (frame.bufferWidth <= 0 || frame.bufferHeight <= 0 ||
            frame.pixels.size() != static_cast<size_t>(frame.bufferWidth) * frame.bufferHeight * 4 ||
            frame.frameIndex != expectedFrame || frame.layerIndex != expectedLayer ||
            (full && (frame.bufferWidth < entry.canvasWidth || frame.bufferHeight < entry.canvasHeight)) ||
            (!full && (frame.frameIndex < 0 || frame.frameIndex >= doc.frameCount() ||
                       frame.layerIndex < 0 || frame.layerIndex >= doc.layerCount())))
            throw std::invalid_argument("Invalid frame history entry");
    }
    if (full) {
        std::vector<std::unique_ptr<Frame>> cels;
        cels.reserve(entry.frames.size());
        for (auto& snapshot : entry.frames) {
            auto cel = std::make_unique<Frame>(entry.canvasWidth, entry.canvasHeight);
            cel->restoreBuffer(std::move(snapshot.pixels), snapshot.bufferWidth, snapshot.bufferHeight);
            cels.push_back(std::move(cel));
        }
        doc.restoreStructure(std::move(cels), entry.layers, entry.holds,
                             entry.canvasWidth, entry.canvasHeight);
        doc.setActiveLayer(entry.activeLayer);
    } else if (!entry.frames.empty()) {
        for (auto& snapshot : entry.frames)
            doc.cel(snapshot.frameIndex, snapshot.layerIndex)
                .restoreBuffer(std::move(snapshot.pixels), snapshot.bufferWidth, snapshot.bufferHeight);
        doc.setActiveLayer(entry.frames.front().layerIndex);
    }
    if (entry.hasPalette && !entry.palette.empty())
        doc.palette().setColors(entry.palette);
    doc.markDirty();
    const int focus = full || entry.frames.empty() ? entry.currentFrame
                                                   : entry.frames.front().frameIndex;
    return std::clamp(focus, 0, doc.frameCount() - 1);
}

} // namespace Framenote
