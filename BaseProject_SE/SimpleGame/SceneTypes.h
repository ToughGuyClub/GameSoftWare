#pragma once
#include "Isometric.h"
#include <algorithm>
#include <vector>

struct Color
{
    float r, g, b, a;
    Color(float red = 1, float green = 1, float blue = 1, float alpha = 1) : r(red), g(green), b(blue), a(alpha)
    {
    }
    Color Shade(float s) const
    {
        return {r * s, g * s, b * s, a};
    }
};

// 화면 위쪽을 원점으로 하는 반열린 픽셀 사각형. 빈 사각형은 그룹 노드에도 사용한다.
struct ClipRect
{
    float left = 0, top = 0, right = 0, bottom = 0;
    bool Empty() const
    {
        return right <= left || bottom <= top;
    }
    bool Intersects(const ClipRect& b) const
    {
        return !Empty() && !b.Empty() && left < b.right && right > b.left && top < b.bottom && bottom > b.top;
    }
    ClipRect Translated(Vec2 p) const
    {
        return {left + p.x, top + p.y, right + p.x, bottom + p.y};
    }
    ClipRect Intersect(const ClipRect& b) const
    {
        return {(std::max)(left, b.left), (std::max)(top, b.top), (std::min)(right, b.right),
                (std::min)(bottom, b.bottom)};
    }
    void Include(const ClipRect& b)
    {
        if (b.Empty())
        {
            return;
        }
        if (Empty())
        {
            *this = b;
            return;
        }
        left = (std::min)(left, b.left);
        top = (std::min)(top, b.top);
        right = (std::max)(right, b.right);
        bottom = (std::max)(bottom, b.bottom);
    }
};

enum class ActorSpace
{
    World,
    Screen
};
enum class ScenePass
{
    World,
    Interface
};
using ActorId = uint64_t;

struct SceneLight
{
    Vec2 position;
    Color color;
    float radius, strength;
    bool castsShadow = false;
};

struct ActorView
{
    Vec2 origin;
    float time;
    const std::vector<SceneLight>& lights;
};
