#pragma once

#include <vector>
#include <cstdint>

namespace Framenote {

class Frame;

struct SelectionRect {
    int x = 0, y = 0, w = 0, h = 0;
    bool empty() const { return w <= 0 || h <= 0; }
};

// How a new shape is merged into the existing selection.
enum class SelectionCombine {
    Replace,
    Add,
    Subtract,
    Intersect
};

class Selection {
public:
    Selection() = default;
    Selection(int canvasW, int canvasH);

    void resize(int canvasW, int canvasH);

    // Select / deselect a rectangular region
    void setRect(int x, int y, int w, int h, bool value = true);

    // Add a rect to the current selection
    void addRect(int x, int y, int w, int h);

    // Remove a rect from the current selection
    void removeRect(int x, int y, int w, int h);

    // Filled ellipse inscribed in the rect.
    void addEllipse(int x, int y, int w, int h, bool value = true);

    // Closed polygon (even-odd fill plus its outline). points = x0,y0,x1,y1,...
    void addPolygon(const std::vector<int>& points, bool value = true);

    // Magic wand: pixels whose color is within `tolerance` (max channel
    // difference, 0..255) of the seed pixel, either contiguous (4-connected)
    // or anywhere in the visible canvas. Fully transparent pixels compare equal.
    void selectByColor(const Frame& cel, int seedX, int seedY, int tolerance,
                       bool contiguous, bool value = true);

    // Every non-transparent pixel of the cel inside the selection bounds.
    void selectOpaque(const Frame& cel);

    // Select all / deselect all
    void selectAll();
    void clear();
    void invert();

    // Boolean operations with another mask of the same size.
    void combine(const Selection& other, SelectionCombine mode);

    // Morphology with a 4-connected neighbourhood, repeated `pixels` times.
    void grow(int pixels);
    void shrink(int pixels);

    // Copy of this selection shifted by (dx, dy); pixels leaving the canvas are dropped.
    Selection translated(int dx, int dy) const;

    bool isSelected(int x, int y) const;
    bool isEmpty() const;
    int  count() const;

    // Tight bounding rect around all selected pixels
    SelectionRect bounds() const;

    int width()  const { return m_width; }
    int height() const { return m_height; }

    const std::vector<bool>& mask() const { return m_mask; }
    void setMask(std::vector<bool> mask, int canvasW, int canvasH);

private:
    int              m_width  = 0;
    int              m_height = 0;
    std::vector<bool> m_mask;

    bool inBounds(int x, int y) const {
        return x >= 0 && y >= 0 && x < m_width && y < m_height;
    }
};

} // namespace Framenote
