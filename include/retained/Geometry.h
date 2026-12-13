#pragma once

#include <algorithm>

namespace Framenote::Retained {

struct Point { float x=0, y=0; };
struct Size { float width=0, height=0; };
struct Rect {
    float x=0, y=0, width=0, height=0;
    bool contains(Point p) const {
        return p.x >= x && p.y >= y && p.x < x + width && p.y < y + height;
    }
    Rect intersected(const Rect& other) const {
        const float left=std::max(x,other.x), top=std::max(y,other.y);
        const float right=std::min(x+width,other.x+other.width);
        const float bottom=std::min(y+height,other.y+other.height);
        return {left,top,std::max(0.0f,right-left),std::max(0.0f,bottom-top)};
    }
};
struct Thickness { float left=0, top=0, right=0, bottom=0; };
struct Color { unsigned char r=0,g=0,b=0,a=255; };

inline Size constrained(Size value, Size available) {
    return {std::min(value.width,available.width),std::min(value.height,available.height)};
}

} // namespace Framenote::Retained
