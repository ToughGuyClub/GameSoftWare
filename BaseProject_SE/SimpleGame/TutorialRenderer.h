#pragma once

#include "Isometric.h"
#include "Dependencies/glew.h"
#include <string>
#include <vector>

struct Color
{
    float r, g, b, a;
    Color(float red, float green, float blue, float alpha = 1)
        : r(red), g(green), b(blue), a(alpha) {}
    Color Shade(float s) const { return { r * s, g * s, b * s, a }; }
};

// Painter's-order 2D geometry. Logical viewport stays 1280x800 when resized.
class TutorialRenderer
{
public:
    bool Initialize();
    void Shutdown();
    void Resize(int width, int height);
    void Begin();
    void Flush();
    void Triangle(Vec2 a, Vec2 b, Vec2 c, Color color);
    void Quad(Vec2 a, Vec2 b, Vec2 c, Vec2 d, Color color);
    void Rect(float x, float y, float w, float h, Color color);
    void Ellipse(Vec2 center, float rx, float ry, Color color);
    void Line(Vec2 a, Vec2 b, float width, Color color);
    void Text(float x, float y, const std::string& text, Color color, bool large = false);
private:
    struct Vertex { float x, y, r, g, b, a; };
    std::vector<Vertex> vertices;
    GLuint program = 0, buffer = 0, vao = 0;
    int viewportX = 0, viewportY = 0, viewportW = 1280, viewportH = 800;
};
