#include "stdafx.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <wincodec.h>
#include "Renderer.h"
#include "RendererShaders.h"
#include "RuntimeCache.h"
#include <algorithm>
#include <map>
#include <iostream>
#include <cstddef>

namespace
{
    GLuint Compile(GLenum type, const char* source)
    {
        GLuint s = glCreateShader(type);
        glShaderSource(s, 1, &source, nullptr);
        glCompileShader(s);
        GLint ok = 0;
        glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok)
        {
            char log[4096] = {};
            glGetShaderInfoLog(s, sizeof(log), nullptr, log);
            std::cerr << "셰이더 컴파일 실패: " << log << std::endl;
            glDeleteShader(s);
            return 0;
        }
        return s;
    }
    GLuint Program(const char* vs, const char* fs)
    {
        GLuint v = Compile(GL_VERTEX_SHADER, vs), f = Compile(GL_FRAGMENT_SHADER, fs);
        if (!v || !f)
        {
            if (v)
                glDeleteShader(v);
            if (f)
                glDeleteShader(f);
            return 0;
        }
        GLuint p = glCreateProgram();
        glAttachShader(p, v);
        glAttachShader(p, f);
        glLinkProgram(p);
        glDeleteShader(v);
        glDeleteShader(f);
        GLint ok = 0;
        glGetProgramiv(p, GL_LINK_STATUS, &ok);
        if (!ok)
        {
            char log[4096] = {};
            glGetProgramInfoLog(p, sizeof(log), nullptr, log);
            std::cerr << "셰이더 링크 실패: " << log << std::endl;
            glDeleteProgram(p);
            return 0;
        }
        return p;
    }
    std::wstring Wide(const std::string& s)
    {
        int count =
            MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), static_cast<int>(s.size()), nullptr, 0);
        if (count <= 0)
            return L"";
        std::wstring w(count, L'\0');
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), static_cast<int>(s.size()), &w[0], count);
        return w;
    }
    GLuint LoadSprite(const wchar_t* filename)
    {
        HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        IWICImagingFactory* factory = nullptr;
        IWICBitmapDecoder* decoder = nullptr;
        IWICBitmapFrameDecode* frame = nullptr;
        IWICFormatConverter* converter = nullptr;
        GLuint tex = 0;
        HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory));
        if (SUCCEEDED(hr))
        {
            wchar_t executable[32768] = {};
            GetModuleFileNameW(nullptr, executable, 32768);
            std::wstring path(executable);
            path = path.substr(0, path.find_last_of(L"\\/")) + L"\\Assets\\" + std::wstring(filename);
            hr = factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad,
                                                    &decoder);
            if (FAILED(hr))
                hr = factory->CreateDecoderFromFilename((L"Assets\\" + std::wstring(filename)).c_str(), nullptr,
                                                        GENERIC_READ, WICDecodeMetadataCacheOnLoad, &decoder);
        }
        if (SUCCEEDED(hr))
            hr = decoder->GetFrame(0, &frame);
        if (SUCCEEDED(hr))
            hr = factory->CreateFormatConverter(&converter);
        if (SUCCEEDED(hr))
            hr = converter->Initialize(frame, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0,
                                       WICBitmapPaletteTypeCustom);
        UINT w = 0, h = 0;
        if (SUCCEEDED(hr))
            hr = converter->GetSize(&w, &h);
        if (SUCCEEDED(hr) && w > 0 && h > 0 && w <= 4096 && h <= 4096)
        {
            std::vector<unsigned char> pixels(static_cast<size_t>(w) * h * 4);
            hr = converter->CopyPixels(nullptr, w * 4, static_cast<UINT>(pixels.size()), pixels.data());
            if (SUCCEEDED(hr))
            {
                glGenTextures(1, &tex);
                glBindTexture(GL_TEXTURE_2D, tex);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            }
        }
        if (converter)
            converter->Release();
        if (frame)
            frame->Release();
        if (decoder)
            decoder->Release();
        if (factory)
            factory->Release();
        if (SUCCEEDED(com))
            CoUninitialize();
        if (!tex)
            std::cerr << "캐릭터 이미지 로딩 실패: Assets 폴더를 확인하세요." << std::endl;
        return tex;
    }
}

struct Renderer::FontState
{
    struct Glyph
    {
        int x, y;
        float advance;
    };
    HDC dc = nullptr;
    HBITMAP bitmap = nullptr;
    HFONT face = nullptr;
    HGDIOBJ oldBitmap = nullptr, oldFont = nullptr;
    unsigned char* bits = nullptr;
    GLuint atlas = 0;
    std::map<wchar_t, Glyph> glyphs;
    std::wstring privateFontPath;
    static int CALLBACK FontAvailable(const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM found)
    {
        *reinterpret_cast<bool*>(found) = true;
        return 0;
    }
    static const int Cell = 48, Size = 2048;
    bool Initialize()
    {
        dc = CreateCompatibleDC(nullptr);
        if (!dc)
            return false;
        BITMAPINFO info = {};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = Cell;
        info.bmiHeader.biHeight = -Cell;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, reinterpret_cast<void**>(&bits), nullptr, 0);
        LOGFONTW query{};
        query.lfCharSet = DEFAULT_CHARSET;
        wcscpy_s(query.lfFaceName, L"맑은 고딕");
        bool hasMalgun = false;
        EnumFontFamiliesExW(dc, &query, FontAvailable, reinterpret_cast<LPARAM>(&hasMalgun), 0);
        const wchar_t* family = L"맑은 고딕";
        if (!hasMalgun)
        {
            wcscpy_s(query.lfFaceName, L"Malgun Gothic");
            EnumFontFamiliesExW(dc, &query, FontAvailable, reinterpret_cast<LPARAM>(&hasMalgun), 0);
            family = L"Malgun Gothic";
        }
        if (!hasMalgun)
        {
            wchar_t executable[32768]{};
            GetModuleFileNameW(nullptr, executable, 32768);
            std::wstring path(executable);
            path = path.substr(0, path.find_last_of(L"\\/")) + L"\\Assets\\Fonts\\NanumGothic-Regular.ttf";
            if (!AddFontResourceExW(path.c_str(), FR_PRIVATE, nullptr))
            {
                std::cerr << "한글 대체 글꼴 로딩 실패: Assets/Fonts/NanumGothic-Regular.ttf\n";
                return false;
            }
            privateFontPath = path;
            family = L"NanumGothic";
        }
        face = CreateFontW(-28, 0, 0, 0, FW_MEDIUM, FALSE, FALSE, FALSE, HANGUL_CHARSET, OUT_DEFAULT_PRECIS,
                           CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, family);
        if (!bitmap || !face || !bits)
            return false;
        oldBitmap = SelectObject(dc, bitmap);
        oldFont = SelectObject(dc, face);
        SetTextColor(dc, RGB(255, 255, 255));
        SetBkColor(dc, RGB(0, 0, 0));
        SetBkMode(dc, TRANSPARENT);
        std::vector<unsigned char> clear(Size * Size * 4, 0);
        glGenTextures(1, &atlas);
        glBindTexture(GL_TEXTURE_2D, atlas);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, Size, Size, 0, GL_RGBA, GL_UNSIGNED_BYTE, clear.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        return true;
    }
    Glyph Get(wchar_t ch)
    {
        auto found = glyphs.find(ch);
        if (found != glyphs.end())
            return found->second;
        const int columns = Size / Cell;
        if (glyphs.size() >= static_cast<size_t>(columns * columns))
            return glyphs.begin()->second;
        std::fill(bits, bits + Cell * Cell * 4, 0);
        TextOutW(dc, 2, 2, &ch, 1);
        GdiFlush();
        SIZE extent = {};
        GetTextExtentPoint32W(dc, &ch, 1, &extent);
        std::vector<unsigned char> rgba(Cell * Cell * 4);
        for (int i = 0; i < Cell * Cell; ++i)
        {
            rgba[i * 4] = rgba[i * 4 + 1] = rgba[i * 4 + 2] = 255;
            rgba[i * 4 + 3] = bits[i * 4];
        }
        int index = static_cast<int>(glyphs.size());
        Glyph glyph{index % columns * Cell, index / columns * Cell, static_cast<float>(extent.cx)};
        glBindTexture(GL_TEXTURE_2D, atlas);
        glTexSubImage2D(GL_TEXTURE_2D, 0, glyph.x, glyph.y, Cell, Cell, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
        glyphs[ch] = glyph;
        return glyph;
    }
    ~FontState()
    {
        if (atlas)
            glDeleteTextures(1, &atlas);
        if (dc)
        {
            if (oldFont)
                SelectObject(dc, oldFont);
            if (oldBitmap)
                SelectObject(dc, oldBitmap);
        }
        if (face)
            DeleteObject(face);
        if (bitmap)
            DeleteObject(bitmap);
        if (dc)
            DeleteDC(dc);
        if (!privateFontPath.empty())
        {
            RemoveFontResourceExW(privateFontPath.c_str(), FR_PRIVATE, nullptr);
        }
    }
};

Renderer::Renderer() = default;
Renderer::~Renderer() = default; // Shutdown is explicit while the GL context is alive.

bool Renderer::MakeTarget(GLuint& fbo, GLuint& tex, int w, int h)
{
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
    return glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
}

bool Renderer::Initialize()
{
    program = Program(RenderShaders::vertex, RenderShaders::fragment);
    postProgram = Program(RenderShaders::postVertex, RenderShaders::postFragment);
    if (!program || !postProgram)
    {
        Shutdown();
        return false;
    }
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &buffer);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    for (GLuint i = 0; i < 6; ++i)
    {
        glEnableVertexAttribArray(i);
    }
    const GLsizei stride = sizeof(RenderQueue::Vertex);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, stride, nullptr);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(offsetof(Vertex, u)));
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(offsetof(Vertex, r)));
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(offsetof(Vertex, material)));
    glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, stride,
                          reinterpret_cast<void*>(offsetof(RenderQueue::Vertex, textureSlot)));
    glVertexAttribPointer(5, 1, GL_FLOAT, GL_FALSE, stride,
                          reinterpret_cast<void*>(offsetof(RenderQueue::Vertex, textureMode)));
    uniforms.world = glGetUniformLocation(program, "world");
    uniforms.time = glGetUniformLocation(program, "time");
    uniforms.lightCount = glGetUniformLocation(program, "lightCount");
    uniforms.lightPos = glGetUniformLocation(program, "lightPos[0]");
    uniforms.lightColor = glGetUniformLocation(program, "lightColor[0]");
    postUniforms.source = glGetUniformLocation(postProgram, "source");
    postUniforms.bloom = glGetUniformLocation(postProgram, "bloom");
    postUniforms.mode = glGetUniformLocation(postProgram, "mode");
    postUniforms.direction = glGetUniformLocation(postProgram, "direction");
    postUniforms.time = glGetUniformLocation(postProgram, "time");
    glUseProgram(program);
    const GLint textureUnits[] = {0, 1, 2, 3, 4, 5, 6, 7};
    static_assert(RenderQueue::TextureSlots == 8, "Update shader sampler count and texture units together");
    static_assert(std::is_standard_layout<RenderQueue::Vertex>::value, "GPU vertex layout must be standard");
    static_assert(offsetof(RenderQueue::Vertex, geometry) == 0, "Geometry must start at the first attribute");
    glUniform1iv(glGetUniformLocation(program, "images[0]"), 8, textureUnits);
    vertices.reserve(120000);
    renderQueue.Reserve(120000, 16);
    LoadModels();
    if (!MakeTarget(sceneFbo, sceneTexture, 1280, 800) || !MakeTarget(bloomFbo[0], bloomTexture[0], 640, 400) ||
        !MakeTarget(bloomFbo[1], bloomTexture[1], 640, 400))
    {
        std::cerr << "후처리 프레임버퍼 생성 실패" << std::endl;
        Shutdown();
        return false;
    }
    font.reset(new FontState());
    if (!font->Initialize())
    {
        std::cerr << "한글 글꼴 초기화 실패" << std::endl;
        Shutdown();
        return false;
    }
    // Ashfall에서 베이크한 OBJ 자세 프레임으로 월드 액터를 그린다. 스프라이트 파일은 실행에 필요하지 않다.
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    return true;
}

void Renderer::Shutdown()
{
    SaveModels();
    font.reset();
    if (spriteTexture)
        glDeleteTextures(1, &spriteTexture);
    if (zombieTexture)
        glDeleteTextures(1, &zombieTexture);
    if (sceneTexture)
        glDeleteTextures(1, &sceneTexture);
    glDeleteTextures(2, bloomTexture);
    if (sceneFbo)
        glDeleteFramebuffers(1, &sceneFbo);
    glDeleteFramebuffers(2, bloomFbo);
    if (buffer)
        glDeleteBuffers(1, &buffer);
    if (vao)
        glDeleteVertexArrays(1, &vao);
    if (program)
        glDeleteProgram(program);
    if (postProgram)
        glDeleteProgram(postProgram);
    zombieTexture = spriteTexture = sceneTexture = sceneFbo = buffer = vao = program = postProgram = 0;
    bloomTexture[0] = bloomTexture[1] = bloomFbo[0] = bloomFbo[1] = 0;
}

void Renderer::Resize(int width, int height)
{
    windowH = height;
    float s = (std::min)(width / 1280.f, height / 800.f);
    viewportW = (std::max)(1, static_cast<int>(1280 * s));
    viewportH = (std::max)(1, static_cast<int>(800 * s));
    viewportX = (width - viewportW) / 2;
    viewportY = (height - viewportH) / 2;
}
Vec2 Renderer::MouseToScreen(int x, int y) const
{
    return {(x - viewportX) * 1280.f / viewportW, (y - (windowH - viewportY - viewportH)) * 800.f / viewportH};
}
void Renderer::Begin(float t)
{
    drawCallCount = 0;
    drawStatistics = {};
    renderQueue.Clear();
    time = t;
    world = true;
    drawOffset = {};
    glDisable(GL_SCISSOR_TEST);
    clipActive = false;
    vertices.clear();
    lamps.clear();
    currentTexture = 0;
    textureMode = 0;
    glBindFramebuffer(GL_FRAMEBUFFER, sceneFbo);
    glViewport(0, 0, 1280, 800);
    glEnable(GL_BLEND);
    glClearColor(.04f, .055f, .075f, 1);
    glClear(GL_COLOR_BUFFER_BIT);
}
void Renderer::Light(Vec2 p, Color c, float radius, float strength)
{
    if (lamps.size() < 24)
        lamps.push_back({p.x, p.y, radius, strength, c});
}
void Renderer::Texture(GLuint tex, int mode)
{
    if (tex != currentTexture || mode != textureMode)
    {
        QueuePendingVertices();
        currentTexture = tex;
        textureMode = mode;
    }
}
void Renderer::QueuePendingVertices()
{
    if (vertices.empty())
    {
        return;
    }
    renderQueue.Append(vertices.data(), vertices.size(), currentTexture, textureMode,
                       clipActive ? currentClip : ClipRect{0, 0, 1280, 800}, drawOffset);
    vertices.clear();
}
void Renderer::Flush()
{
    QueuePendingVertices();
    const auto& queuedVertices = renderQueue.Vertices();
    if (queuedVertices.empty())
    {
        return;
    }
    glUseProgram(program);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    // 패스의 모든 배치를 한 번 업로드하고 연속 범위로 그린다.
    glBufferData(GL_ARRAY_BUFFER, queuedVertices.size() * sizeof(RenderQueue::Vertex), queuedVertices.data(),
                 GL_STREAM_DRAW);
    glUniform1i(uniforms.world, world ? 1 : 0);
    glUniform1f(uniforms.time, time);
    glUniform1i(uniforms.lightCount, static_cast<int>(lamps.size()));
    float positions[96] = {}, colors[96] = {};
    for (size_t i = 0; i < lamps.size(); ++i)
    {
        const Lamp& l = lamps[i];
        positions[i * 4] = l.x;
        positions[i * 4 + 1] = l.y;
        positions[i * 4 + 2] = l.radius;
        positions[i * 4 + 3] = l.power;
        colors[i * 4] = l.color.r;
        colors[i * 4 + 1] = l.color.g;
        colors[i * 4 + 2] = l.color.b;
        colors[i * 4 + 3] = 1;
    }
    if (!lamps.empty())
    {
        glUniform4fv(uniforms.lightPos, static_cast<GLsizei>(lamps.size()), positions);
        glUniform4fv(uniforms.lightColor, static_cast<GLsizei>(lamps.size()), colors);
    }
    for (const RenderQueue::Batch& batch : renderQueue.Batches())
    {
        ApplyClip(batch.clip);
        for (size_t i = 0; i < RenderQueue::TextureSlots; ++i)
        {
            glActiveTexture(GL_TEXTURE0 + static_cast<GLenum>(i));
            // 사용하지 않는 슬롯에서도 이전 후처리 FBO 텍스처 참조를 제거한다.
            glBindTexture(GL_TEXTURE_2D, batch.textures[i]);
        }
        DrawArrays(GL_TRIANGLES, static_cast<GLint>(batch.firstVertex), static_cast<GLsizei>(batch.vertexCount));
    }
    glActiveTexture(GL_TEXTURE0);
    glDisable(GL_SCISSOR_TEST);
    renderQueue.Clear();
}
void Renderer::DrawArrays(GLenum mode, GLint first, GLsizei count, bool postProcess)
{
    glDrawArrays(mode, first, count);
    // 월드/UI 배치와 후처리 모두 실제 OpenGL 드로우 호출 시점에 집계한다.
    ++drawCallCount;
    if (postProcess)
    {
        ++drawStatistics.postProcess;
    }
    else if (world)
    {
        ++drawStatistics.world;
    }
    else
    {
        ++drawStatistics.ui;
    }
}
void Renderer::PostPass(GLuint target, int w, int h, int mode, GLuint input, GLuint bloom, float dx, float dy)
{
    glBindFramebuffer(GL_FRAMEBUFFER, target);
    if (target)
        glViewport(0, 0, w, h);
    else
        glViewport(viewportX, viewportY, viewportW, viewportH);
    glUseProgram(postProgram);
    glBindVertexArray(vao);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, input);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, bloom);
    glUniform1i(postUniforms.source, 0);
    glUniform1i(postUniforms.bloom, 1);
    glUniform1i(postUniforms.mode, mode);
    glUniform2f(postUniforms.direction, dx, dy);
    glUniform1f(postUniforms.time, time);
    DrawArrays(GL_TRIANGLES, 0, 3, true);
    glActiveTexture(GL_TEXTURE0);
}
void Renderer::EndWorld()
{
    ResetClip();
    Flush();
    glDisable(GL_BLEND);
    PostPass(bloomFbo[0], 640, 400, 0, sceneTexture, 0, 0, 0);
    for (int i = 0; i < 2; ++i)
    {
        PostPass(bloomFbo[1], 640, 400, 1, bloomTexture[0], 0, 1.f / 640, 0);
        PostPass(bloomFbo[0], 640, 400, 1, bloomTexture[1], 0, 0, 1.f / 400);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glClearColor(.015f, .02f, .025f, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    PostPass(0, 1280, 800, 2, sceneTexture, bloomTexture[0], 0, 0);
    world = false;
    currentTexture = 0;
    textureMode = 0;
    glEnable(GL_BLEND);
}
void Renderer::Triangle(Vec2 a, Vec2 b, Vec2 c, Color col)
{
    Texture(0, 0);
    for (Vec2 p : {a, b, c})
        vertices.push_back({p.x, p.y, 0, 0, col.r, col.g, col.b, col.a, 0});
}
void Renderer::Quad(Vec2 a, Vec2 b, Vec2 c, Vec2 d, Color col)
{
    Triangle(a, b, c, col);
    Triangle(a, c, d, col);
}
void Renderer::MaterialQuad(Vec2 a, Vec2 b, Vec2 c, Vec2 d, Color col, int mat, float u, float v, float offsetU,
                            float offsetV)
{
    Texture(0, 0);
    Vec2 points[] = {a, b, c, a, c, d};
    Vec2 uv[] = {{0, 0}, {u, 0}, {u, v}, {0, 0}, {u, v}, {0, v}};
    for (Vec2& coord : uv)
    {
        coord = coord + Vec2(offsetU, offsetV);
    }
    for (int i = 0; i < 6; ++i)
        vertices.push_back(
            {points[i].x, points[i].y, uv[i].x, uv[i].y, col.r, col.g, col.b, col.a, static_cast<float>(mat)});
}
void Renderer::Rect(float x, float y, float w, float h, Color c)
{
    Quad({x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}, c);
}
void Renderer::Ellipse(Vec2 p, float rx, float ry, Color c)
{
    for (int i = 0; i < 32; ++i)
    {
        float a = i * 6.2831853f / 32, b = (i + 1) * 6.2831853f / 32;
        Triangle(p, p + Vec2(std::cos(a) * rx, std::sin(a) * ry), p + Vec2(std::cos(b) * rx, std::sin(b) * ry), c);
    }
}
void Renderer::Line(Vec2 a, Vec2 b, float width, Color c)
{
    Vec2 d = b - a;
    float length = Length(d);
    if (length < .001f)
        return;
    Vec2 n(-d.y / length * width * .5f, d.x / length * width * .5f);
    Quad(a + n, b + n, b - n, a - n, c);
}
void Renderer::Glow(Vec2 p, float radius, Color c, float intensity)
{
    Texture(0, 0);
    // Emissive radial falloff has interpolated alpha, no concentric hard bands.
    for (int i = 0; i < 32; ++i)
    {
        float a = i * 6.2831853f / 32, b = (i + 1) * 6.2831853f / 32;
        vertices.push_back({p.x, p.y, 0, 0, c.r * intensity, c.g * intensity, c.b * intensity, c.a, 4});
        for (float angle : {a, b})
            vertices.push_back({p.x + std::cos(angle) * radius, p.y + std::sin(angle) * radius * .7f, 0, 0,
                                c.r * intensity, c.g * intensity, c.b * intensity, 0, 4});
    }
}
void Renderer::TexturedQuad(Vec2 p, Vec2 size, float u0, float v0, float u1, float v1, Color c)
{
    Vec2 points[] = {p, p + Vec2(size.x, 0), p + size, p, p + size, p + Vec2(0, size.y)};
    Vec2 uv[] = {{u0, v0}, {u1, v0}, {u1, v1}, {u0, v0}, {u1, v1}, {u0, v1}};
    for (int i = 0; i < 6; ++i)
        vertices.push_back({points[i].x, points[i].y, uv[i].x, uv[i].y, c.r, c.g, c.b, c.a, 0});
}
void Renderer::Sprite(Vec2 feet, int direction, int frame, float recoil, Color tint)
{
    Texture(spriteTexture, 2);
    float u = frame / 4.f, v = direction / 8.f;
    TexturedQuad(feet + Vec2(-55, -105 + recoil), {110, 110}, u + .001f, v + .0005f, u + .249f, v + .1245f, tint);
}
void Renderer::Text(float x, float y, const std::string& s, Color c, bool large)
{
    WrappedText(x, y, 10000, s, c, large);
}
void Renderer::WrappedText(float x, float y, float width, const std::string& s, Color c, bool large)
{
    if (!font)
        return;
    Texture(font->atlas, 1);
    float scale = (large ? 20.f : 15.f) / 28.f;
    float cursor = x;
    for (wchar_t ch : Wide(s))
    {
        if (ch == L'\n')
        {
            cursor = x;
            y += large ? 29.f : 23.f;
            continue;
        }
        FontState::Glyph glyph = font->Get(ch);
        if (cursor + glyph.advance * scale > x + width)
        {
            cursor = x;
            y += large ? 29.f : 23.f;
        }
        float u = glyph.x / 2048.f, v = glyph.y / 2048.f;
        TexturedQuad({cursor - 2 * scale, y - 29 * scale}, {48 * scale, 48 * scale}, u, v, u + 48.f / 2048,
                     v + 48.f / 2048, c);
        cursor += glyph.advance * scale;
    }
}

void Renderer::ZombieSprite(Vec2 feet, int direction, int frame, Color tint)
{
    Texture(zombieTexture, 2);
    float u = frame / 4.f, v = direction / 4.f;
    TexturedQuad(feet + Vec2(-42, -79), {84, 84}, u + .001f, v + .001f, u + .249f, v + .249f, tint);
}

void Renderer::SetClip(ClipRect rectangle)
{
    rectangle = rectangle.Intersect({0, 0, 1280, 800});
    if (clipActive && rectangle.left == currentClip.left && rectangle.top == currentClip.top &&
        rectangle.right == currentClip.right && rectangle.bottom == currentClip.bottom)
    {
        return;
    }
    QueuePendingVertices();
    currentClip = rectangle;
    clipActive = true;
}

void Renderer::ApplyClip(ClipRect rectangle)
{
    float sx = world ? 1.f : viewportW / 1280.f;
    float sy = world ? 1.f : viewportH / 800.f;
    int left = static_cast<int>(std::floor(rectangle.left * sx));
    int right = static_cast<int>(std::ceil(rectangle.right * sx));
    int top = static_cast<int>(std::floor(rectangle.top * sy));
    int bottom = static_cast<int>(std::ceil(rectangle.bottom * sy));
    int originX = world ? 0 : viewportX;
    int originY = world ? 0 : viewportY;
    int height = world ? 800 : viewportH;
    glEnable(GL_SCISSOR_TEST);
    glScissor(originX + left, originY + height - bottom, rectangle.Empty() ? 0 : (std::max)(0, right - left),
              rectangle.Empty() ? 0 : (std::max)(0, bottom - top));
}

void Renderer::ResetClip()
{
    if (!clipActive)
    {
        return;
    }
    QueuePendingVertices();
    clipActive = false;
}

void Renderer::SetDrawOffset(Vec2 offset)
{
    if (offset.x == drawOffset.x && offset.y == drawOffset.y)
    {
        return;
    }
    QueuePendingVertices();
    drawOffset = offset;
}
