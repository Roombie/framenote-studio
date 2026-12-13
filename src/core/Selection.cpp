#include "core/Selection.h"
#include "core/Frame.h"
#include "tools/ShapeRasterizer.h"

#include <algorithm>
#include <cstdlib>
#include <stdexcept>
#include <utility>
#include <vector>

namespace Framenote {

Selection::Selection(int canvasW, int canvasH) {
    resize(canvasW, canvasH);
}

void Selection::resize(int canvasW, int canvasH) {
    m_width  = std::max(0, canvasW);
    m_height = std::max(0, canvasH);
    m_mask.assign(static_cast<size_t>(m_width) * static_cast<size_t>(m_height), false);
}

void Selection::setMask(std::vector<bool> mask, int canvasW, int canvasH) {
    if (canvasW < 0 || canvasH < 0 ||
        mask.size() != static_cast<size_t>(canvasW) * static_cast<size_t>(canvasH))
        throw std::invalid_argument("Selection mask size does not match canvas");
    m_width = canvasW;
    m_height = canvasH;
    m_mask = std::move(mask);
}

void Selection::setRect(int x, int y, int w, int h, bool value) {
    for (int py = y; py < y + h; ++py)
        for (int px = x; px < x + w; ++px)
            if (inBounds(px, py))
                m_mask[static_cast<size_t>(py * m_width + px)] = value;
}

void Selection::addRect(int x, int y, int w, int h) {
    setRect(x, y, w, h, true);
}

void Selection::removeRect(int x, int y, int w, int h) {
    setRect(x, y, w, h, false);
}

void Selection::addEllipse(int x, int y, int w, int h, bool value) {
    if (w <= 0 || h <= 0) return;
    ShapeRasterizer::rasterizeEllipse(x, y, x + w - 1, y + h - 1, true, [&](int px, int py) {
        if (inBounds(px, py)) m_mask[static_cast<size_t>(py * m_width + px)] = value;
    });
}

void Selection::addPolygon(const std::vector<int>& points, bool value) {
    const int n = static_cast<int>(points.size() / 2);
    if (n == 0) return;

    auto plot = [&](int px, int py) {
        if (inBounds(px, py)) m_mask[static_cast<size_t>(py * m_width + px)] = value;
    };

    // Outline, so thin lassos still select the pixels they were drawn over.
    for (int i = 0; i < n; ++i) {
        const int j = (i + 1) % n;
        ShapeRasterizer::rasterizeLine(points[i * 2], points[i * 2 + 1],
                                       points[j * 2], points[j * 2 + 1], plot);
    }
    if (n < 3) return;

    // Even-odd scanline fill through pixel centers.
    int minY = points[1], maxY = points[1];
    for (int i = 0; i < n; ++i) { minY = std::min(minY, points[i * 2 + 1]); maxY = std::max(maxY, points[i * 2 + 1]); }
    minY = std::max(minY, 0);
    maxY = std::min(maxY, m_height - 1);

    std::vector<double> crossings;
    for (int py = minY; py <= maxY; ++py) {
        const double cy = py + 0.5;
        crossings.clear();
        for (int i = 0; i < n; ++i) {
            const int j = (i + 1) % n;
            const double x0 = points[i * 2] + 0.5, y0 = points[i * 2 + 1] + 0.5;
            const double x1 = points[j * 2] + 0.5, y1 = points[j * 2 + 1] + 0.5;
            if ((y0 <= cy && y1 > cy) || (y1 <= cy && y0 > cy)) {
                const double t = (cy - y0) / (y1 - y0);
                crossings.push_back(x0 + t * (x1 - x0));
            }
        }
        std::sort(crossings.begin(), crossings.end());
        for (size_t k = 0; k + 1 < crossings.size(); k += 2) {
            const int xStart = static_cast<int>(std::ceil(crossings[k] - 0.5));
            const int xEnd = static_cast<int>(std::floor(crossings[k + 1] - 0.5));
            for (int px = std::max(0, xStart); px <= std::min(m_width - 1, xEnd); ++px) plot(px, py);
        }
    }
}

namespace {
uint32_t normalizedColor(uint32_t argb) {
    return (argb >> 24) == 0 ? 0u : argb;
}
bool colorsMatch(uint32_t a, uint32_t b, int tolerance) {
    if (a == b) return true;
    if (tolerance <= 0) return false;
    for (int shift = 0; shift < 32; shift += 8) {
        const int ca = static_cast<int>((a >> shift) & 0xFF);
        const int cb = static_cast<int>((b >> shift) & 0xFF);
        if (std::abs(ca - cb) > tolerance) return false;
    }
    return true;
}
}

void Selection::selectByColor(const Frame& cel, int seedX, int seedY, int tolerance,
                              bool contiguous, bool value) {
    if (!inBounds(seedX, seedY)) return;
    tolerance = std::clamp(tolerance, 0, 255);
    const uint32_t seed = normalizedColor(cel.getPixel(seedX, seedY));

    if (!contiguous) {
        for (int y = 0; y < m_height; ++y)
            for (int x = 0; x < m_width; ++x)
                if (colorsMatch(seed, normalizedColor(cel.getPixel(x, y)), tolerance))
                    m_mask[static_cast<size_t>(y * m_width + x)] = value;
        return;
    }

    std::vector<bool> visited(m_mask.size(), false);
    std::vector<std::pair<int, int>> stack;
    stack.emplace_back(seedX, seedY);
    visited[static_cast<size_t>(seedY * m_width + seedX)] = true;
    while (!stack.empty()) {
        auto [x, y] = stack.back();
        stack.pop_back();
        if (!colorsMatch(seed, normalizedColor(cel.getPixel(x, y)), tolerance)) continue;
        m_mask[static_cast<size_t>(y * m_width + x)] = value;
        const int nx[4] = {x + 1, x - 1, x, x};
        const int ny[4] = {y, y, y + 1, y - 1};
        for (int i = 0; i < 4; ++i) {
            if (!inBounds(nx[i], ny[i])) continue;
            const size_t idx = static_cast<size_t>(ny[i] * m_width + nx[i]);
            if (visited[idx]) continue;
            visited[idx] = true;
            stack.emplace_back(nx[i], ny[i]);
        }
    }
}

void Selection::selectOpaque(const Frame& cel) {
    for (int y = 0; y < m_height; ++y)
        for (int x = 0; x < m_width; ++x)
            m_mask[static_cast<size_t>(y * m_width + x)] = (cel.getPixel(x, y) >> 24) != 0;
}

void Selection::selectAll() {
    std::fill(m_mask.begin(), m_mask.end(), true);
}

void Selection::clear() {
    std::fill(m_mask.begin(), m_mask.end(), false);
}

void Selection::invert() {
    for (size_t i = 0; i < m_mask.size(); ++i) m_mask[i] = !m_mask[i];
}

void Selection::combine(const Selection& other, SelectionCombine mode) {
    if (other.m_width != m_width || other.m_height != m_height)
        throw std::invalid_argument("Selection sizes differ");
    switch (mode) {
    case SelectionCombine::Replace:
        m_mask = other.m_mask;
        break;
    case SelectionCombine::Add:
        for (size_t i = 0; i < m_mask.size(); ++i) if (other.m_mask[i]) m_mask[i] = true;
        break;
    case SelectionCombine::Subtract:
        for (size_t i = 0; i < m_mask.size(); ++i) if (other.m_mask[i]) m_mask[i] = false;
        break;
    case SelectionCombine::Intersect:
        for (size_t i = 0; i < m_mask.size(); ++i) m_mask[i] = m_mask[i] && other.m_mask[i];
        break;
    }
}

void Selection::grow(int pixels) {
    for (int step = 0; step < pixels; ++step) {
        std::vector<bool> next = m_mask;
        for (int y = 0; y < m_height; ++y)
            for (int x = 0; x < m_width; ++x) {
                if (!m_mask[static_cast<size_t>(y * m_width + x)]) continue;
                if (x > 0)            next[static_cast<size_t>(y * m_width + x - 1)] = true;
                if (x + 1 < m_width)  next[static_cast<size_t>(y * m_width + x + 1)] = true;
                if (y > 0)            next[static_cast<size_t>((y - 1) * m_width + x)] = true;
                if (y + 1 < m_height) next[static_cast<size_t>((y + 1) * m_width + x)] = true;
            }
        m_mask = std::move(next);
    }
}

void Selection::shrink(int pixels) {
    for (int step = 0; step < pixels; ++step) {
        std::vector<bool> next = m_mask;
        for (int y = 0; y < m_height; ++y)
            for (int x = 0; x < m_width; ++x) {
                const size_t idx = static_cast<size_t>(y * m_width + x);
                if (!m_mask[idx]) continue;
                const bool edge = !isSelected(x - 1, y) || !isSelected(x + 1, y) ||
                                  !isSelected(x, y - 1) || !isSelected(x, y + 1);
                if (edge) next[idx] = false;
            }
        m_mask = std::move(next);
    }
}

Selection Selection::translated(int dx, int dy) const {
    Selection result(m_width, m_height);
    for (int y = 0; y < m_height; ++y)
        for (int x = 0; x < m_width; ++x) {
            if (!m_mask[static_cast<size_t>(y * m_width + x)]) continue;
            const int nx = x + dx, ny = y + dy;
            if (result.inBounds(nx, ny)) result.m_mask[static_cast<size_t>(ny * m_width + nx)] = true;
        }
    return result;
}

bool Selection::isSelected(int x, int y) const {
    if (!inBounds(x, y)) return false;
    return m_mask[static_cast<size_t>(y * m_width + x)];
}

bool Selection::isEmpty() const {
    for (bool b : m_mask)
        if (b) return false;
    return true;
}

int Selection::count() const {
    int total = 0;
    for (bool b : m_mask) if (b) ++total;
    return total;
}

SelectionRect Selection::bounds() const {
    int minX = m_width, minY = m_height, maxX = -1, maxY = -1;
    for (int y = 0; y < m_height; ++y) {
        for (int x = 0; x < m_width; ++x) {
            if (m_mask[static_cast<size_t>(y * m_width + x)]) {
                minX = std::min(minX, x);
                minY = std::min(minY, y);
                maxX = std::max(maxX, x);
                maxY = std::max(maxY, y);
            }
        }
    }
    if (maxX < 0) return {};
    return { minX, minY, maxX - minX + 1, maxY - minY + 1 };
}

} // namespace Framenote
