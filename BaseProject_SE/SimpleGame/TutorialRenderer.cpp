#include "stdafx.h"
#include "TutorialRenderer.h"
#include "Dependencies/freeglut.h"
#include <algorithm>
#include <iostream>

namespace
{
    GLuint Compile(GLenum type, const char* source)
    {
        GLuint shader = glCreateShader(type);
        glShaderSource(shader, 1, &source, nullptr);
        glCompileShader(shader);
        GLint ok = 0;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
        if (!ok)
        {
            char log[2048] = {};
            glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
            std::cerr << log << std::endl;
            glDeleteShader(shader);
            return 0;
        }
        return shader;
    }
}

bool TutorialRenderer::Initialize()
{
    const char* vs = "#version 330\nlayout(location=0) in vec2 pos;"
        "layout(location=1) in vec4 color; out vec4 tint;"
        "void main(){gl_Position=vec4(pos.x/640.0-1.0,1.0-pos.y/400.0,0,1);tint=color;}";
    const char* fs = "#version 330\nin vec4 tint;out vec4 frag;void main(){frag=tint;}";
    GLuint vert = Compile(GL_VERTEX_SHADER, vs);
    GLuint frag = Compile(GL_FRAGMENT_SHADER, fs);
    if (!vert || !frag)
    {
        if (vert) glDeleteShader(vert);
        if (frag) glDeleteShader(frag);
        return false;
    }
    program = glCreateProgram();
    glAttachShader(program, vert);
    glAttachShader(program, frag);
    glLinkProgram(program);
    glDeleteShader(vert);
    glDeleteShader(frag);
    GLint ok = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok)
    {
        char log[2048] = {};
        glGetProgramInfoLog(program, sizeof(log), nullptr, log);
        std::cerr << log << std::endl;
        Shutdown();
        return false;
    }
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &buffer);
    vertices.reserve(60000);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    return true;
}

void TutorialRenderer::Shutdown()
{
    if (buffer) glDeleteBuffers(1, &buffer);
    if (vao) glDeleteVertexArrays(1, &vao);
    if (program) glDeleteProgram(program);
    buffer = vao = program = 0;
}

void TutorialRenderer::Resize(int width, int height)
{
    const float scale = (std::min)(width / 1280.0f, height / 800.0f);
    viewportW = (std::max)(1, static_cast<int>(1280 * scale));
    viewportH = (std::max)(1, static_cast<int>(800 * scale));
    viewportX = (width - viewportW) / 2;
    viewportY = (height - viewportH) / 2;
}

void TutorialRenderer::Begin()
{
    glClearColor(0.025f, 0.035f, 0.045f, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glViewport(viewportX, viewportY, viewportW, viewportH);
    vertices.clear();
}

void TutorialRenderer::Flush()
{
    if (vertices.empty()) return;
    glUseProgram(program);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STREAM_DRAW);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(2 * sizeof(float)));
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(vertices.size()));
    glBindVertexArray(0);
    vertices.clear();
}

void TutorialRenderer::Triangle(Vec2 a, Vec2 b, Vec2 c, Color col)
{
    for (Vec2 p : { a, b, c }) vertices.push_back({ p.x, p.y, col.r, col.g, col.b, col.a });
}
void TutorialRenderer::Quad(Vec2 a, Vec2 b, Vec2 c, Vec2 d, Color col)
{
    Triangle(a, b, c, col); Triangle(a, c, d, col);
}
void TutorialRenderer::Rect(float x, float y, float w, float h, Color c)
{
    Quad({ x,y }, { x+w,y }, { x+w,y+h }, { x,y+h }, c);
}
void TutorialRenderer::Ellipse(Vec2 center, float rx, float ry, Color c)
{
    for (int i = 0; i < 24; ++i)
    {
        float a = i * 6.2831853f / 24, b = (i + 1) * 6.2831853f / 24;
        Triangle(center, center + Vec2(std::cos(a)*rx, std::sin(a)*ry),
            center + Vec2(std::cos(b)*rx, std::sin(b)*ry), c);
    }
}
void TutorialRenderer::Line(Vec2 a, Vec2 b, float width, Color c)
{
    Vec2 delta = b - a;
    float length = Length(delta);
    if (length < 0.001f) return;
    Vec2 n(-delta.y / length * width * 0.5f, delta.x / length * width * 0.5f);
    Quad(a+n, b+n, b-n, a-n, c);
}
void TutorialRenderer::Text(float x, float y, const std::string& text, Color c, bool large)
{
    Flush();
    // Bitmap HUD uses the explicitly requested OpenGL compatibility context.
    glUseProgram(0);
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0,1280,800,0,-1,1);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glColor4f(c.r,c.g,c.b,c.a);
    glRasterPos2f(x,y);
    void* font = large ? GLUT_BITMAP_HELVETICA_18 : GLUT_BITMAP_HELVETICA_12;
    for (unsigned char ch : text) glutBitmapCharacter(font, ch);
}
