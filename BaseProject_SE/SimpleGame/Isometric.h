#pragma once

#include <cmath>
#include <cstdint>
#include <tuple>

struct Vec2
{
    float x, y;
    Vec2(float px = 0, float py = 0) : x(px), y(py)
    {
    }
    Vec2 operator+(Vec2 b) const
    {
        return {x + b.x, y + b.y};
    }
    Vec2 operator-(Vec2 b) const
    {
        return {x - b.x, y - b.y};
    }
    Vec2 operator*(float s) const
    {
        return {x * s, y * s};
    }
};

inline float Length(Vec2 v)
{
    return std::sqrt(v.x * v.x + v.y * v.y);
}

// World units are tiles. Screen Y points down. Height is measured in pixels.
struct Isometric
{
    static Vec2 Project(Vec2 world, float height = 0)
    {
        return {(world.x - world.y) * 40.0f, (world.x + world.y) * 20.0f - height};
    }
    static Vec2 UnprojectGround(Vec2 screen)
    {
        return {screen.x / 80.0f + screen.y / 40.0f, screen.y / 40.0f - screen.x / 80.0f};
    }
};

struct RenderSortKey
{
    int layer;
    float groundDepth;
    int bias;
    uint32_t stableId;
    bool operator<(const RenderSortKey& b) const
    {
        return std::tie(layer, groundDepth, bias, stableId) < std::tie(b.layer, b.groundDepth, b.bias, b.stableId);
    }
};
