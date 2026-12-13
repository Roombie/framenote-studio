#include "tools/EditorActions.h"
#include "core/DocumentTab.h"
#include "tools/SelectionTool.h"
#include "tools/MoveTool.h"

#include <algorithm>
#include <memory>
#include <utility>
#include <vector>

namespace Framenote {

void commitFloatingPixels(DocumentTab& tab, ToolManager& tools) {
    if (!tab.hasFloating || !tab.document || !tab.timeline) return;
    ToolEvent event{};
    event.selection = tab.selection.get();
    event.tab = &tab;
    const int index = tab.timeline->currentFrame();
    if (tab.floatingSource == FloatingSource::Selection) {
        auto* tool = static_cast<SelectionTool*>(tools.getTool(ToolType::Select));
        if (tool) tool->commitFloat(*tab.document, index, event);
    } else if (tab.floatingSource == FloatingSource::CanvasMove) {
        auto* tool = static_cast<MoveTool*>(tools.getTool(ToolType::Move));
        if (tool) tool->commitFloat(*tab.document, index, event);
    }
}

namespace {

std::vector<uint8_t> visiblePixels(const Frame& cel, int w, int h) {
    std::vector<uint8_t> out(static_cast<size_t>(w) * h * 4, 0);
    const int copyW = std::min(w, cel.bufferWidth());
    const int copyH = std::min(h, cel.bufferHeight());
    const auto& src = cel.pixels();
    for (int y = 0; y < copyH; ++y)
        std::copy_n(src.data() + static_cast<size_t>(y) * cel.bufferWidth() * 4,
                    static_cast<size_t>(copyW) * 4,
                    out.data() + static_cast<size_t>(y) * w * 4);
    return out;
}

Transform::Region maskRegion(const Selection& selection, int x, int y, int w, int h) {
    Transform::Region region;
    region.x = x; region.y = y; region.w = w; region.h = h;
    region.pixels.assign(static_cast<size_t>(w) * h * 4, 0);
    region.owned.assign(static_cast<size_t>(w) * h, 0);
    for (int py = 0; py < h; ++py)
        for (int px = 0; px < w; ++px)
            region.owned[static_cast<size_t>(py) * w + px] = selection.isSelected(x + px, y + py) ? 1 : 0;
    return region;
}

bool transformSprite(DocumentTab& tab, ToolManager& tools, TransformKind kind) {
    Document& doc = *tab.document;
    const int cw = doc.canvasSize().width;
    const int ch = doc.canvasSize().height;
    const int current = tab.timeline->currentFrame();

    commitFloatingPixels(tab, tools);
    tab.timeline->pause();
    tab.history->push(History::captureDocument(doc, current));

    int newW = cw, newH = ch;
    if (Transform::swapsDimensions(kind)) std::swap(newW, newH);

    std::vector<std::unique_ptr<Frame>> cels;
    std::vector<Layer> layers;
    std::vector<int> holds;
    for (int l = 0; l < doc.layerCount(); ++l) layers.push_back(doc.layer(l));
    for (int f = 0; f < doc.frameCount(); ++f) {
        holds.push_back(doc.frameHold(f));
        for (int l = 0; l < doc.layerCount(); ++l) {
            std::vector<uint8_t> pixels = visiblePixels(doc.cel(f, l), cw, ch);
            int w = cw, h = ch;
            Transform::apply(kind, pixels, w, h, 4);
            auto cel = std::make_unique<Frame>(newW, newH);
            cel->restoreBuffer(std::move(pixels), newW, newH);
            cels.push_back(std::move(cel));
        }
    }

    const int activeLayer = doc.activeLayer();
    doc.restoreStructure(std::move(cels), std::move(layers), std::move(holds), newW, newH);
    doc.setActiveLayer(activeLayer);

    if (newW != cw || newH != ch) {
        if (tab.renderer) tab.renderer->resize(newW, newH);
        if (tab.selection) tab.selection->resize(newW, newH);
    }
    else if (tab.selection && !tab.selection->isEmpty()) {
        Transform::Region region = maskRegion(*tab.selection, 0, 0, cw, ch);
        Transform::transform(region, kind);
        Selection rotated(cw, ch);
        Transform::toSelection(region, rotated);
        *tab.selection = std::move(rotated);
    }
    return true;
}

bool transformFloating(DocumentTab& tab, TransformKind kind) {
    const int oldW = tab.floatW, oldH = tab.floatH;
    if (oldW <= 0 || oldH <= 0) return false;

    int w = oldW, h = oldH;
    Transform::apply(kind, tab.floatPixels, w, h, 4);
    tab.floatW = w;
    tab.floatH = h;
    Transform::recenter(tab.floatOffsetX, tab.floatOffsetY, oldW, oldH, w, h);

    // Keep the selection mask in step so the commit translates the right shape.
    if (tab.selection && !tab.selection->isEmpty()) {
        Transform::Region region = maskRegion(*tab.selection, tab.floatStartX, tab.floatStartY, oldW, oldH);
        Transform::transform(region, kind);
        Selection rotated(tab.selection->width(), tab.selection->height());
        Transform::toSelection(region, rotated);
        *tab.selection = std::move(rotated);
        tab.floatStartX = region.x;
        tab.floatStartY = region.y;
    }
    else {
        Transform::recenter(tab.floatStartX, tab.floatStartY, oldW, oldH, w, h);
    }

    tab.document->markDirty();
    return true;
}

} // namespace

bool applyTransform(DocumentTab& tab, ToolManager& tools, TransformKind kind, TransformScope scope) {
    if (!tab.document || !tab.timeline || !tab.history) return false;

    if (scope == TransformScope::Sprite)
        return transformSprite(tab, tools, kind);

    if (tab.hasFloating)
        return transformFloating(tab, kind);

    Document& doc = *tab.document;
    if (!doc.activeLayerEditable()) return false;

    const int cw = doc.canvasSize().width;
    const int ch = doc.canvasSize().height;
    const int current = tab.timeline->currentFrame();
    const bool hasSelection = tab.selection && !tab.selection->isEmpty();

    tab.timeline->pause();
    tab.history->push(History::captureCel(doc, current));
    Frame& cel = doc.frame(current);

    Transform::Region region;
    if (hasSelection) {
        const SelectionRect b = tab.selection->bounds();
        region = Transform::lift(cel, b.x, b.y, b.w, b.h, tab.selection.get());
    }
    else {
        region = Transform::lift(cel, 0, 0, cw, ch, nullptr);
    }
    Transform::clearOwned(cel, region);
    Transform::transform(region, kind);
    Transform::stamp(cel, region, cw, ch);

    if (hasSelection) {
        Selection moved(cw, ch);
        Transform::toSelection(region, moved);
        *tab.selection = std::move(moved);
    }

    doc.markDirty();
    return true;
}

void selectAllPixels(DocumentTab& tab, ToolManager& tools) {
    if (!tab.selection) return;
    commitFloatingPixels(tab, tools);
    tab.selection->selectAll();
}

void deselectAll(DocumentTab& tab, ToolManager& tools) {
    if (!tab.selection) return;
    commitFloatingPixels(tab, tools);
    tab.selection->clear();
}

void invertSelection(DocumentTab& tab, ToolManager& tools) {
    if (!tab.selection) return;
    commitFloatingPixels(tab, tools);
    tab.selection->invert();
}

void growSelection(DocumentTab& tab, ToolManager& tools, int pixels) {
    if (!tab.selection) return;
    commitFloatingPixels(tab, tools);
    tab.selection->grow(pixels);
}

void shrinkSelection(DocumentTab& tab, ToolManager& tools, int pixels) {
    if (!tab.selection) return;
    commitFloatingPixels(tab, tools);
    tab.selection->shrink(pixels);
}

void selectLayerContent(DocumentTab& tab, ToolManager& tools) {
    if (!tab.selection || !tab.document || !tab.timeline) return;
    commitFloatingPixels(tab, tools);
    tab.selection->selectOpaque(tab.document->frame(tab.timeline->currentFrame()));
}

} // namespace Framenote
