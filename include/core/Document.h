#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "Frame.h"
#include "Layer.h"
#include "Palette.h"
#include "DocumentOrigin.h"

namespace Framenote {

struct CanvasSize {
    int width  = 128;
    int height = 128;
};

enum class PlaybackMode {
    Once = 0,
    Loop,
    PingPong
};

// Document is the root in-memory representation of a .framenote file.
// It owns the layer list, one cel (Frame) per layer per animation frame,
// per-frame holds, playback metadata, and the palette. Zero SDL/ImGui
// dependencies.
//
// Layer index 0 is the bottom layer. frame(i) returns the cel of the active
// layer so pixel tools keep editing one buffer; composite() blends all visible
// layers for display and export.
class Document {
public:
    static constexpr int MAX_HOLD = 99;

    Document();
    explicit Document(int width, int height);

    // ── Frames ────────────────────────────────────────────────────────────────
    int             frameCount()  const { return static_cast<int>(m_frames.size()); }
    Frame&          frame(int index);                 // active layer cel
    const Frame&    frame(int index) const;
    Frame&          cel(int frameIndex, int layerIndex);
    const Frame&    cel(int frameIndex, int layerIndex) const;
    int             addFrame();                       // Appends a blank frame, returns index
    int             insertFrame(int index);           // Inserts a blank frame before index
    void            duplicateFrame(int index);        // Inserts copy after index
    void            deleteFrame(int index);
    void            moveFrame(int from, int to);

    // Hold: how many ticks (1/fps) the frame is displayed. 1..MAX_HOLD.
    int  frameHold(int index) const;
    void setFrameHold(int index, int hold);

    // ── Layers ────────────────────────────────────────────────────────────────
    int          layerCount() const { return static_cast<int>(m_layers.size()); }
    Layer&       layer(int index);
    const Layer& layer(int index) const;
    int          activeLayer() const { return m_activeLayer; }
    void         setActiveLayer(int index);
    const Layer& activeLayerInfo() const { return layer(m_activeLayer); }
    bool         activeLayerEditable() const { return activeLayerInfo().editable(); }

    int  addLayer(const std::string& name = "", int insertAt = -1); // -1: above active
    void duplicateLayer(int index);                                  // copy inserted above
    void deleteLayer(int index);                                     // keeps at least one
    void moveLayer(int from, int to);
    bool mergeLayerDown(int index);                                  // index > 0
    void flattenLayers();                                            // visible layers only

    // ── Compositing ───────────────────────────────────────────────────────────
    // Blends visible layers into a BGRA buffer of canvas width*height*4.
    void     composite(int frameIndex, std::vector<uint8_t>& outBGRA) const;
    Frame    compositeFrame(int frameIndex) const;
    uint32_t compositePixel(int frameIndex, int x, int y) const;

    // ── Structure replacement (history, loading) ──────────────────────────────
    // `cels` is frame-major: cels[frame * layerCount + layer].
    void restoreStructure(std::vector<std::unique_ptr<Frame>> cels,
                          std::vector<Layer> layers,
                          std::vector<int> holds,
                          int width, int height);

    // Grows every cel to the new size and updates the visible canvas size.
    void resizeCanvas(int width, int height);

    // ── Playback metadata ─────────────────────────────────────────────────────
    int  fps()         const { return m_fps; }
    void setFps(int fps);

    PlaybackMode playbackMode() const { return m_playbackMode; }
    void         setPlaybackMode(PlaybackMode mode);

    // Loop range (inclusive, zero-based); -1/-1 means the whole animation.
    bool hasLoopRange() const { return m_loopStart >= 0 && m_loopEnd >= 0; }
    int  loopStart() const { return m_loopStart; }
    int  loopEnd()   const { return m_loopEnd; }
    void setLoopRange(int start, int end);
    void clearLoopRange();

    // ── Canvas size ───────────────────────────────────────────────────────────
    CanvasSize canvasSize() const { return m_canvasSize; }
    void setCanvasSize(int w, int h) { m_canvasSize = {w, h}; }

    // ── Palette ───────────────────────────────────────────────────────────────
    Palette&       palette()       { return m_palette; }
    const Palette& palette() const { return m_palette; }

    // ── Dirty flag (unsaved changes) ──────────────────────────────────────────
    bool isDirty()      const { return m_dirty; }
    void markDirty()          { m_dirty = true; ++m_revision; }
    void clearDirty()         { m_dirty = false; }

    // Incremented on every markDirty(); lets caches detect changes cheaply.
    uint64_t revision() const { return m_revision; }

    // ── File path ─────────────────────────────────────────────────────────────
    const DocumentOrigin& origin() const { return m_origin; }
    void setOrigin(DocumentOrigin origin) { m_origin = std::move(origin); }

    // Compatibility bridge for the existing desktop UI.
    const std::string& filePath() const { return m_origin.opaqueId; }
    void setFilePath(const std::string& path) {
        m_origin = path.empty() ? DocumentOrigin{} : DocumentOrigin::localFile(path);
    }

private:
    struct FrameRecord {
        std::vector<std::unique_ptr<Frame>> cels; // one per layer
        int hold = 1;
    };

    void checkFrame(int index) const;
    void checkLayer(int index) const;
    void clampLoopRange();
    Frame compositeFrameImpl(const FrameRecord& record) const;

    CanvasSize               m_canvasSize;
    std::vector<FrameRecord> m_frames;
    std::vector<Layer>       m_layers;
    int                      m_activeLayer = 0;
    Palette                  m_palette;
    int                      m_fps          = 8;
    PlaybackMode             m_playbackMode = PlaybackMode::Loop;
    int                      m_loopStart    = -1;
    int                      m_loopEnd      = -1;
    bool                     m_dirty        = false;
    uint64_t                 m_revision     = 0;
    DocumentOrigin           m_origin;
};

} // namespace Framenote
