#pragma once

#include "tools/Transform.h"

namespace Framenote {
struct DocumentTab;
class ToolManager;

// Resolve floating pixels before changing frames, saving, exporting, or undoing.
void commitFloatingPixels(DocumentTab& tab, ToolManager& tools);

enum class TransformScope {
    Auto,   // floating pixels, else the selection, else the active cel
    Sprite  // every cel of every frame; 90-degree rotations swap the canvas size
};

// Applies a flip/rotation and records history. Returns false when nothing
// could be transformed (for example a locked or hidden active layer).
bool applyTransform(DocumentTab& tab, ToolManager& tools, TransformKind kind, TransformScope scope);

// Selection commands. Each commits floating pixels first.
void selectAllPixels(DocumentTab& tab, ToolManager& tools);
void deselectAll(DocumentTab& tab, ToolManager& tools);
void invertSelection(DocumentTab& tab, ToolManager& tools);
void growSelection(DocumentTab& tab, ToolManager& tools, int pixels);
void shrinkSelection(DocumentTab& tab, ToolManager& tools, int pixels);
void selectLayerContent(DocumentTab& tab, ToolManager& tools);
}
