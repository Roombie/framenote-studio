#include "core/Document.h"
#include "core/Canvas.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace Framenote {

Document::Document() : Document(128, 128) {}

Document::Document(int width, int height)
    : m_canvasSize{width, height}
{
    m_palette.loadDefault();
    m_layers.push_back(Layer{defaultLayerName(0)});
}

// ── Validation helpers ────────────────────────────────────────────────────────

void Document::checkFrame(int index) const {
    if (index < 0 || index >= static_cast<int>(m_frames.size()))
        throw std::out_of_range("Frame index out of range");
}

void Document::checkLayer(int index) const {
    if (index < 0 || index >= static_cast<int>(m_layers.size()))
        throw std::out_of_range("Layer index out of range");
}

// ── Frames ────────────────────────────────────────────────────────────────────

Frame& Document::frame(int index) {
    return cel(index, m_activeLayer);
}

const Frame& Document::frame(int index) const {
    return cel(index, m_activeLayer);
}

Frame& Document::cel(int frameIndex, int layerIndex) {
    checkFrame(frameIndex);
    checkLayer(layerIndex);
    return *m_frames[frameIndex].cels[layerIndex];
}

const Frame& Document::cel(int frameIndex, int layerIndex) const {
    checkFrame(frameIndex);
    checkLayer(layerIndex);
    return *m_frames[frameIndex].cels[layerIndex];
}

int Document::addFrame() {
    return insertFrame(frameCount());
}

int Document::insertFrame(int index) {
    index = std::clamp(index, 0, frameCount());

    FrameRecord record;
    record.cels.reserve(m_layers.size());
    for (size_t i = 0; i < m_layers.size(); ++i)
        record.cels.push_back(std::make_unique<Frame>(m_canvasSize.width, m_canvasSize.height));

    m_frames.insert(m_frames.begin() + index, std::move(record));
    if (hasLoopRange()) {
        if (index <= m_loopStart) ++m_loopStart;
        if (index <= m_loopEnd) ++m_loopEnd;
        clampLoopRange();
    }
    markDirty();
    return index;
}

void Document::duplicateFrame(int index) {
    if (index < 0 || index >= frameCount()) return;

    FrameRecord copy;
    copy.hold = m_frames[index].hold;
    copy.cels.reserve(m_layers.size());
    for (const auto& cel : m_frames[index].cels)
        copy.cels.push_back(std::make_unique<Frame>(cel->clone()));

    m_frames.insert(m_frames.begin() + index + 1, std::move(copy));
    if (hasLoopRange()) {
        if (index < m_loopStart) ++m_loopStart;
        if (index < m_loopEnd) ++m_loopEnd;
        clampLoopRange();
    }
    markDirty();
}

void Document::deleteFrame(int index) {
    if (index < 0 || index >= frameCount()) return;
    if (m_frames.size() == 1) return; // always keep at least one frame

    m_frames.erase(m_frames.begin() + index);
    if (hasLoopRange()) {
        if (index < m_loopStart) --m_loopStart;
        if (index <= m_loopEnd) --m_loopEnd;
        if (m_loopEnd < m_loopStart) clearLoopRange();
        else clampLoopRange();
    }
    markDirty();
}

void Document::moveFrame(int from, int to) {
    const int count = frameCount();
    if (from < 0 || from >= count || to < 0 || to >= count || from == to) return;

    FrameRecord record = std::move(m_frames[from]);
    m_frames.erase(m_frames.begin() + from);
    m_frames.insert(m_frames.begin() + to, std::move(record));
    markDirty();
}

int Document::frameHold(int index) const {
    checkFrame(index);
    return m_frames[index].hold;
}

void Document::setFrameHold(int index, int hold) {
    checkFrame(index);
    hold = std::clamp(hold, 1, MAX_HOLD);
    if (m_frames[index].hold == hold) return;
    m_frames[index].hold = hold;
    markDirty();
}

// ── Layers ────────────────────────────────────────────────────────────────────

Layer& Document::layer(int index) {
    checkLayer(index);
    return m_layers[index];
}

const Layer& Document::layer(int index) const {
    checkLayer(index);
    return m_layers[index];
}

void Document::setActiveLayer(int index) {
    m_activeLayer = std::clamp(index, 0, layerCount() - 1);
}

int Document::addLayer(const std::string& name, int insertAt) {
    if (insertAt < 0) insertAt = m_activeLayer + 1;
    insertAt = std::clamp(insertAt, 0, layerCount());

    Layer info;
    info.name = name.empty() ? defaultLayerName(layerCount()) : name;
    m_layers.insert(m_layers.begin() + insertAt, info);

    for (auto& record : m_frames) {
        record.cels.insert(record.cels.begin() + insertAt,
                           std::make_unique<Frame>(m_canvasSize.width, m_canvasSize.height));
    }

    m_activeLayer = insertAt;
    markDirty();
    return insertAt;
}

void Document::duplicateLayer(int index) {
    if (index < 0 || index >= layerCount()) return;

    Layer copy = m_layers[index];
    copy.name += " copy";
    m_layers.insert(m_layers.begin() + index + 1, copy);

    for (auto& record : m_frames) {
        auto clone = std::make_unique<Frame>(record.cels[index]->clone());
        record.cels.insert(record.cels.begin() + index + 1, std::move(clone));
    }

    m_activeLayer = index + 1;
    markDirty();
}

void Document::deleteLayer(int index) {
    if (index < 0 || index >= layerCount()) return;
    if (layerCount() == 1) return; // always keep at least one layer

    m_layers.erase(m_layers.begin() + index);
    for (auto& record : m_frames)
        record.cels.erase(record.cels.begin() + index);

    if (m_activeLayer > index) --m_activeLayer;
    m_activeLayer = std::clamp(m_activeLayer, 0, layerCount() - 1);
    markDirty();
}

void Document::moveLayer(int from, int to) {
    const int count = layerCount();
    if (from < 0 || from >= count || to < 0 || to >= count || from == to) return;

    Layer info = m_layers[from];
    m_layers.erase(m_layers.begin() + from);
    m_layers.insert(m_layers.begin() + to, info);

    for (auto& record : m_frames) {
        auto cel = std::move(record.cels[from]);
        record.cels.erase(record.cels.begin() + from);
        record.cels.insert(record.cels.begin() + to, std::move(cel));
    }

    if (m_activeLayer == from) m_activeLayer = to;
    else if (from < m_activeLayer && to >= m_activeLayer) --m_activeLayer;
    else if (from > m_activeLayer && to <= m_activeLayer) ++m_activeLayer;
    markDirty();
}

bool Document::mergeLayerDown(int index) {
    if (index <= 0 || index >= layerCount()) return false;

    const int opacity = m_layers[index].visible ? m_layers[index].opacity : 0;
    for (auto& record : m_frames) {
        Canvas::compositeCelOnto(*record.cels[index - 1], *record.cels[index],
                                 m_canvasSize.width, m_canvasSize.height, opacity);
    }

    deleteLayer(index);
    m_activeLayer = index - 1;
    markDirty();
    return true;
}

void Document::flattenLayers() {
    for (auto& record : m_frames) {
        auto flat = std::make_unique<Frame>(compositeFrameImpl(record));
        record.cels.clear();
        record.cels.push_back(std::move(flat));
    }
    Layer only;
    only.name = defaultLayerName(0);
    m_layers.assign(1, only);
    m_activeLayer = 0;
    markDirty();
}

// ── Compositing ───────────────────────────────────────────────────────────────

void Document::composite(int frameIndex, std::vector<uint8_t>& out) const {
    checkFrame(frameIndex);
    const int w = m_canvasSize.width;
    const int h = m_canvasSize.height;
    out.assign(static_cast<size_t>(w) * static_cast<size_t>(h) * 4u, 0);

    const FrameRecord& record = m_frames[frameIndex];
    for (size_t l = 0; l < m_layers.size(); ++l) {
        const Layer& info = m_layers[l];
        if (!info.visible || info.opacity == 0) continue;
        Canvas::compositeCel(out, w, h, *record.cels[l], info.opacity);
    }
}

Frame Document::compositeFrameImpl(const FrameRecord& record) const {
    const int w = m_canvasSize.width;
    const int h = m_canvasSize.height;
    std::vector<uint8_t> pixels(static_cast<size_t>(w) * static_cast<size_t>(h) * 4u, 0);
    for (size_t l = 0; l < m_layers.size(); ++l) {
        const Layer& info = m_layers[l];
        if (!info.visible || info.opacity == 0) continue;
        Canvas::compositeCel(pixels, w, h, *record.cels[l], info.opacity);
    }
    Frame result(w, h);
    result.restoreBuffer(std::move(pixels), w, h);
    return result;
}

Frame Document::compositeFrame(int frameIndex) const {
    checkFrame(frameIndex);
    return compositeFrameImpl(m_frames[frameIndex]);
}

uint32_t Document::compositePixel(int frameIndex, int x, int y) const {
    checkFrame(frameIndex);
    if (x < 0 || y < 0 || x >= m_canvasSize.width || y >= m_canvasSize.height)
        return 0;

    uint32_t acc = 0;
    const FrameRecord& record = m_frames[frameIndex];
    for (size_t l = 0; l < m_layers.size(); ++l) {
        const Layer& info = m_layers[l];
        if (!info.visible || info.opacity == 0) continue;
        acc = Canvas::blendOver(acc, record.cels[l]->getPixel(x, y), info.opacity);
    }
    return acc;
}

// ── Structure ─────────────────────────────────────────────────────────────────

void Document::restoreStructure(std::vector<std::unique_ptr<Frame>> cels,
                                std::vector<Layer> layers,
                                std::vector<int> holds,
                                int width, int height) {
    if (layers.empty())
        throw std::invalid_argument("Document must have at least one layer");
    if (holds.empty())
        throw std::invalid_argument("Document must have at least one frame");
    if (cels.size() != holds.size() * layers.size())
        throw std::invalid_argument("Cel count does not match frames and layers");
    for (const auto& cel : cels) {
        if (!cel || cel->width() != width || cel->height() != height)
            throw std::invalid_argument("Cel and canvas dimensions must match");
    }

    std::vector<FrameRecord> frames;
    frames.reserve(holds.size());
    size_t next = 0;
    for (int hold : holds) {
        FrameRecord record;
        record.hold = std::clamp(hold, 1, MAX_HOLD);
        for (size_t l = 0; l < layers.size(); ++l)
            record.cels.push_back(std::move(cels[next++]));
        frames.push_back(std::move(record));
    }

    m_frames = std::move(frames);
    m_layers = std::move(layers);
    m_canvasSize = {width, height};
    m_activeLayer = std::clamp(m_activeLayer, 0, layerCount() - 1);
    clampLoopRange();
    markDirty();
}

void Document::resizeCanvas(int width, int height) {
    if (width <= 0 || height <= 0 || width > 8192 || height > 8192)
        throw std::invalid_argument("Canvas dimensions must be between 1 and 8192");

    for (auto& record : m_frames) {
        for (auto& cel : record.cels) {
            cel->expandBuffer(width, height);
            cel->setVisibleSize(width, height);
        }
    }
    m_canvasSize = {width, height};
    markDirty();
}

// ── Playback metadata ─────────────────────────────────────────────────────────

void Document::setFps(int fps) {
    int clamped = fps < 1 ? 1 : (fps > 60 ? 60 : fps);
    if (m_fps == clamped) return;

    m_fps = clamped;
    markDirty();
}

void Document::setPlaybackMode(PlaybackMode mode) {
    if (m_playbackMode == mode) return;
    m_playbackMode = mode;
    markDirty();
}

void Document::setLoopRange(int start, int end) {
    if (start < 0 || end < 0) { clearLoopRange(); return; }
    if (start > end) std::swap(start, end);
    const int last = std::max(0, frameCount() - 1);
    start = std::clamp(start, 0, last);
    end = std::clamp(end, 0, last);
    if (m_loopStart == start && m_loopEnd == end) return;
    m_loopStart = start;
    m_loopEnd = end;
    markDirty();
}

void Document::clearLoopRange() {
    if (!hasLoopRange()) return;
    m_loopStart = -1;
    m_loopEnd = -1;
    markDirty();
}

void Document::clampLoopRange() {
    if (!hasLoopRange()) return;
    const int last = std::max(0, frameCount() - 1);
    m_loopStart = std::clamp(m_loopStart, 0, last);
    m_loopEnd = std::clamp(m_loopEnd, 0, last);
    if (m_loopStart > m_loopEnd) std::swap(m_loopStart, m_loopEnd);
}

} // namespace Framenote
