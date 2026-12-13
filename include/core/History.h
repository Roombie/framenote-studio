#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/Layer.h"
#include "core/Palette.h"

namespace Framenote {
class Document;

// One cel's pixel buffer.
struct Snapshot {
    int frameIndex = 0;
    int layerIndex = 0;
    int bufferWidth = 0;
    int bufferHeight = 0;
    std::vector<uint8_t> pixels;
};

// Three kinds of entries:
//  - Drawing entries record only the edited cels (canvasWidth == 0, no palette).
//  - Palette entries record only the palette (canvasWidth == 0, hasPalette).
//  - Full entries (canvasWidth > 0) record every cel, the layer list, holds,
//    the palette, canvas size, focused frame, and active layer. They are used
//    for structural changes such as frame/layer insertion, deletion, reordering,
//    canvas resize, transforms of the whole sprite, and palette remaps.
struct HistoryEntry {
    int canvasWidth = 0;
    int canvasHeight = 0;
    int currentFrame = -1;
    int activeLayer = 0;
    std::vector<Layer> layers;   // full entries only
    std::vector<int> holds;      // full entries only
    std::vector<Snapshot> frames; // frame-major cels for full entries
    bool hasPalette = false;
    std::vector<Color> palette;

    bool isFull() const { return canvasWidth > 0; }
    bool isPaletteOnly() const { return !isFull() && hasPalette && frames.empty(); }
    size_t memoryBytes() const;
};

class History {
public:
    static constexpr int MAX_STEPS = 50;
    static constexpr size_t DEFAULT_MEMORY_LIMIT = 64u * 1024u * 1024u;
    explicit History(size_t memoryLimit = DEFAULT_MEMORY_LIMIT)
        : m_memoryLimit(memoryLimit) {}

    void push(Snapshot snapshot);
    void push(HistoryEntry entry);
    bool canUndo() const { return !m_undoStack.empty(); }
    bool canRedo() const { return !m_redoStack.empty(); }
    const HistoryEntry* nextUndo() const;
    const HistoryEntry* nextRedo() const;
    HistoryEntry undo(HistoryEntry current);
    HistoryEntry redo(HistoryEntry current);
    void clear();
    size_t memoryBytes() const;
    size_t memoryLimit() const { return m_memoryLimit; }
    void setMemoryLimit(size_t bytes);

    // Snapshot of the active layer's cel for `frameIndex`.
    static Snapshot captureCel(const Document& doc, int frameIndex);
    static Snapshot captureCel(const Document& doc, int frameIndex, int layerIndex);
    static HistoryEntry captureDocument(const Document& doc, int currentFrame);
    static HistoryEntry capturePalette(const Document& doc, int currentFrame);
    static HistoryEntry captureCurrent(const Document& doc, const HistoryEntry& target,
                                       int currentFrame);
    // Returns the frame to focus. Validates entries before mutating the document.
    static int restore(Document& doc, HistoryEntry& entry);

private:
    void trim();
    size_t m_memoryLimit;
    std::vector<HistoryEntry> m_undoStack;
    std::vector<HistoryEntry> m_redoStack;
};
} // namespace Framenote
